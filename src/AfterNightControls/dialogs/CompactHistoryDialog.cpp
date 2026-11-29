// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "dialogs/CompactHistoryDialog.h"

#include "components/AnInfoBanner.h"
#include "controls/HomeParts.h"
#include "controls/HomeProjectsRow.h"
#include "theme/AnDesignTokens.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <verdigris/wobjectimpl.h>

#include <utility>

W_OBJECT_IMPL(an::ui::CompactHistoryDialog)

namespace an::ui
{

namespace
{

/// A size as the dialog says it: in gigabytes to one decimal, as Home writes a project's.
QString sizeText(const std::uint64_t bytes)
{
    return homeSizeText(static_cast<qint64>(bytes));
}

QString stepsText(const std::size_t steps)
{
    return steps == 1u ? QCoreApplication::translate("an::ui::CompactHistoryDialog", "1 step")
                       : QCoreApplication::translate("an::ui::CompactHistoryDialog", "%1 steps").arg(steps);
}

} // namespace

struct CompactHistoryDialog::Impl
{
    QVBoxLayout* column = nullptr;
    QBoxLayout* inner = nullptr;
    QHBoxLayout* buttons = nullptr;
    std::vector<CompactHistoryImage> images;
    Operation plan;
    Operation compact;
    CompactHistoryUnlisted unlisted;

    QRadioButton* lastSteps = nullptr;
    QSpinBox* steps = nullptr;
    QRadioButton* currentState = nullptr;
    QCheckBox* setAside = nullptr;
    QCheckBox* unlistedBox = nullptr;

    /// Whether the histories no image lists are offered and taken.
    [[nodiscard]] bool takesUnlisted() const
    {
        return unlisted.bytes > 0u && unlisted.remove && unlistedBox != nullptr && unlistedBox->isChecked();
    }
    HomeText* frees = nullptr;
    AnInfoBanner* warning = nullptr;
    QPushButton* cancel = nullptr;
    QPushButton* compactButton = nullptr;

    // The plan asked for last, and what its answers came to; a plan's answer for an earlier choice is dropped.
    quint64 generation = 0;
    std::size_t answered = 0;
    std::uint64_t planned = 0;
    bool planLanded = false;

    // The compaction on its way.
    bool compacting = false;
    std::size_t compacted = 0;
    std::uint64_t freed = 0;
    /// The images' compactions refused in the compaction under way.
    std::size_t refused = 0;
};

CompactHistoryDialog::CompactHistoryDialog(std::vector<CompactHistoryImage> images, Operation plan, Operation compact,
                                           QWidget* parent)
    : CompactHistoryDialog(std::move(images), std::move(plan), std::move(compact), CompactHistoryUnlisted{}, parent)
{
}

CompactHistoryDialog::CompactHistoryDialog(std::vector<CompactHistoryImage> images, Operation plan, Operation compact,
                                           CompactHistoryUnlisted unlisted, QWidget* parent)
    : QDialog(parent), m_impl(std::make_unique<Impl>())
{
    Impl& impl = *m_impl;
    impl.images = std::move(images);
    impl.plan = std::move(plan);
    impl.compact = std::move(compact);
    impl.unlisted = std::move(unlisted);
    setObjectName(QStringLiteral("compactHistoryDialog"));
    setWindowTitle(tr("Compact History"));
    setModal(true);

    auto* column = new QVBoxLayout(this);
    impl.column = column;

    // Each image, its steps and their size.
    column->addWidget(new HomeText(HomeText::Role::Strong, tr("The undo history of the project's images"), this));
    for (const QString& row : imageRows())
    {
        auto* line = new HomeText(HomeText::Role::Mono, row, this);
        line->setObjectName(QStringLiteral("compactHistoryImage"));
        line->setElideMode(Qt::ElideMiddle);
        line->setToolTip(row);
        column->addWidget(line);
    }

    // What is kept.
    column->addWidget(new HomeText(HomeText::Role::Strong, tr("Keep"), this));
    auto* keep = new QButtonGroup(this);
    auto* stepsRow = new QHBoxLayout();
    stepsRow->setContentsMargins(0, 0, 0, 0);
    impl.inner = stepsRow;
    impl.lastSteps = new QRadioButton(tr("The last"), this);
    impl.lastSteps->setObjectName(QStringLiteral("compactHistoryKeepLast"));
    impl.lastSteps->setChecked(true);
    keep->addButton(impl.lastSteps);
    stepsRow->addWidget(impl.lastSteps);
    impl.steps = new QSpinBox(this);
    impl.steps->setObjectName(QStringLiteral("compactHistorySteps"));
    impl.steps->setRange(1, 999);
    impl.steps->setValue(kStepsKeptAtFirst);
    impl.steps->setSuffix(tr(" steps"));
    stepsRow->addWidget(impl.steps);
    stepsRow->addStretch(1);
    column->addLayout(stepsRow);
    impl.currentState = new QRadioButton(tr("Only the current state"), this);
    impl.currentState->setObjectName(QStringLiteral("compactHistoryKeepCurrent"));
    keep->addButton(impl.currentState);
    column->addWidget(impl.currentState);
    std::uint64_t setAside = 0;
    for (const CompactHistoryImage& image : impl.images)
    {
        setAside += image.detachedBytes;
    }
    impl.setAside = new QCheckBox(tr("Remove the histories set aside too (%1)").arg(sizeText(setAside)), this);
    impl.setAside->setObjectName(QStringLiteral("compactHistoryRemoveSetAside"));
    impl.setAside->setVisible(setAside > 0u);
    column->addWidget(impl.setAside);
    // The histories no image lists: an image removed from the project, or one whose record gave way, leaves its
    // history's folder where it was, counted in the project's storage and listed by nothing.
    impl.unlistedBox = new QCheckBox(
        tr("Remove the history of images that are no longer the project's too (%1)").arg(sizeText(impl.unlisted.bytes)),
        this);
    impl.unlistedBox->setObjectName(QStringLiteral("compactHistoryRemoveUnlisted"));
    impl.unlistedBox->setVisible(impl.unlisted.bytes > 0u && static_cast<bool>(impl.unlisted.remove));
    column->addWidget(impl.unlistedBox);

    impl.frees = new HomeText(HomeText::Role::Body, QString(), this);
    impl.frees->setObjectName(QStringLiteral("compactHistoryFrees"));
    column->addWidget(impl.frees);
    column->addStretch(1);

    impl.warning = new AnInfoBanner(tr("Compacting removes the step files of the steps it does not keep and rewrites "
                                       "each history's index. It cannot be undone."),
                                    AnInfoBanner::Tone::Warning, this);
    impl.warning->setObjectName(QStringLiteral("compactHistoryWarning"));
    column->addWidget(impl.warning);

    auto* buttons = new QHBoxLayout();
    buttons->setContentsMargins(0, 0, 0, 0);
    impl.buttons = buttons;
    buttons->addStretch(1);
    impl.cancel = new QPushButton(tr("Cancel"), this);
    impl.cancel->setObjectName(QStringLiteral("compactHistoryCancel"));
    impl.cancel->setAutoDefault(false);
    buttons->addWidget(impl.cancel);
    impl.compactButton = new QPushButton(tr("Compact"), this);
    impl.compactButton->setObjectName(QStringLiteral("compactHistoryCompact"));
    impl.compactButton->setProperty("anButtonVariant", QStringLiteral("destructive"));
    buttons->addWidget(impl.compactButton);
    column->addLayout(buttons);

    QObject::connect(impl.cancel, &QPushButton::clicked, this, &QDialog::reject);
    QObject::connect(impl.compactButton, &QPushButton::clicked, this, [this]() { compactAll(); });
    QObject::connect(impl.lastSteps, &QRadioButton::toggled, this, [this]() { replan(); });
    QObject::connect(impl.steps, &QSpinBox::valueChanged, this, [this]() { replan(); });
    QObject::connect(impl.setAside, &QCheckBox::toggled, this, [this]() { replan(); });
    QObject::connect(impl.unlistedBox, &QCheckBox::toggled, this, [this]() { replan(); });
    replan();
}

bool CompactHistoryDialog::event(QEvent* event)
{
    const bool handled = QDialog::event(event);
    if (event->type() == QEvent::Polish || event->type() == QEvent::StyleChange)
    {
        const DesignTokens& t = tokens();
        Impl& impl = *m_impl;
        impl.column->setSpacing(t.spacing.md);
        impl.inner->setSpacing(t.spacing.sm);
        impl.buttons->setSpacing(t.spacing.sm);
    }
    return handled;
}

CompactHistoryDialog::~CompactHistoryDialog() = default;

QStringList CompactHistoryDialog::imageRows() const
{
    QStringList rows;
    for (const CompactHistoryImage& image : m_impl->images)
    {
        QString row =
            image.name + QStringLiteral(" · ") + stepsText(image.steps) + QStringLiteral(" · ") + sizeText(image.bytes);
        if (image.detachedBytes > 0u)
        {
            row += QStringLiteral(" · ") + tr("%1 set aside").arg(sizeText(image.detachedBytes));
        }
        rows.append(row);
    }
    return rows;
}

QRadioButton* CompactHistoryDialog::keepLastSteps() const
{
    return m_impl->lastSteps;
}

QSpinBox* CompactHistoryDialog::stepsToKeep() const
{
    return m_impl->steps;
}

QRadioButton* CompactHistoryDialog::keepCurrentState() const
{
    return m_impl->currentState;
}

QCheckBox* CompactHistoryDialog::removeSetAside() const
{
    return m_impl->setAside;
}

QCheckBox* CompactHistoryDialog::removeUnlisted() const
{
    return m_impl->unlistedBox;
}

history::HistoryCompaction CompactHistoryDialog::choice() const
{
    history::HistoryCompaction what;
    what.keep = m_impl->currentState->isChecked() ? history::HistoryCompaction::Keep::CurrentState
                                                  : history::HistoryCompaction::Keep::LastSteps;
    what.steps = static_cast<std::size_t>((std::max)(1, m_impl->steps->value()));
    what.removeDetached = !m_impl->setAside->isHidden() && m_impl->setAside->isChecked();
    return what;
}

QString CompactHistoryDialog::freesText() const
{
    return m_impl->frees->text();
}

std::uint64_t CompactHistoryDialog::plannedBytes() const noexcept
{
    return m_impl->planLanded ? m_impl->planned + (m_impl->takesUnlisted() ? m_impl->unlisted.bytes : 0u) : 0u;
}

void CompactHistoryDialog::sayThePlan()
{
    Impl& impl = *m_impl;
    impl.planLanded = true;
    const std::uint64_t whole = plannedBytes();
    if (whole > 0u)
    {
        impl.frees->setText(tr("It frees %1.").arg(sizeText(whole)));
    }
    else
    {
        impl.frees->setText(impl.images.empty() ? tr("There is no undo history to compact.")
                                                : tr("It frees nothing: every step is kept."));
    }
    impl.compactButton->setEnabled(whole > 0u);
}

QString CompactHistoryDialog::warningText() const
{
    return m_impl->warning->message();
}

QPushButton* CompactHistoryDialog::compactButton() const
{
    return m_impl->compactButton;
}

void CompactHistoryDialog::replan()
{
    Impl& impl = *m_impl;
    if (impl.compacting)
    {
        return;
    }
    impl.steps->setEnabled(impl.lastSteps->isChecked());
    const quint64 generation = ++impl.generation;
    impl.answered = 0;
    impl.planned = 0;
    impl.planLanded = false;
    impl.frees->setText(tr("Measuring what it frees..."));
    impl.compactButton->setEnabled(false);
    if (impl.images.empty() || !impl.plan)
    {
        // No image's history to plan: what is freed is the histories no image lists, when they are taken.
        sayThePlan();
        return;
    }
    const history::HistoryCompaction what = choice();
    const QPointer<CompactHistoryDialog> self(this);
    const std::size_t count = impl.images.size();
    for (const CompactHistoryImage& image : impl.images)
    {
        impl.plan(image.id, what, [self, generation, count](const history::HistoryCompactionResult& result) {
            if (!self || generation != self->m_impl->generation)
            {
                return;
            }
            Impl& landed = *self->m_impl;
            if (result.ok)
            {
                landed.planned += result.bytesFreed;
            }
            if (++landed.answered < count)
            {
                return;
            }
            self->sayThePlan();
        });
    }
}

void CompactHistoryDialog::compactAll()
{
    Impl& impl = *m_impl;
    if (impl.compacting || !impl.compact)
    {
        return;
    }
    const bool unlistedToo = impl.takesUnlisted();
    impl.compacting = true;
    impl.compacted = 0;
    impl.freed = 0;
    impl.refused = 0;
    for (QWidget* part : {static_cast<QWidget*>(impl.lastSteps), static_cast<QWidget*>(impl.steps),
                          static_cast<QWidget*>(impl.currentState), static_cast<QWidget*>(impl.setAside),
                          static_cast<QWidget*>(impl.unlistedBox), static_cast<QWidget*>(impl.compactButton)})
    {
        part->setEnabled(false);
    }
    impl.frees->setText(tr("Compacting..."));
    const history::HistoryCompaction what = choice();
    const QPointer<CompactHistoryDialog> self(this);
    // Each image's compaction, and the removal of the histories no image lists when it was taken: the dialog closes
    // once every one of them has answered.
    const std::size_t count = impl.images.size() + (unlistedToo ? 1u : 0u);
    const auto landed = [self, count](const std::uint64_t bytesFreed) {
        if (!self)
        {
            return;
        }
        Impl& ended = *self->m_impl;
        ended.freed += bytesFreed;
        if (++ended.compacted < count)
        {
            return;
        }
        emit self->compacted(static_cast<quint64>(ended.freed));
        if (ended.refused == 0u)
        {
            self->accept();
            return;
        }
        // A compaction refused is said, and the choices are offered again: the dialog stays.
        ended.compacting = false;
        for (QWidget* part : {static_cast<QWidget*>(ended.lastSteps), static_cast<QWidget*>(ended.steps),
                              static_cast<QWidget*>(ended.currentState), static_cast<QWidget*>(ended.setAside),
                              static_cast<QWidget*>(ended.unlistedBox), static_cast<QWidget*>(ended.compactButton)})
        {
            part->setEnabled(true);
        }
        ended.frees->setText(
            tr("%n image's history could not be compacted: it is open in a view, or its record could not be written. "
               "The others freed %1.",
               nullptr, static_cast<int>(ended.refused))
                .arg(sizeText(ended.freed)));
    };
    for (const CompactHistoryImage& image : impl.images)
    {
        impl.compact(image.id, what, [self, landed](const history::HistoryCompactionResult& result) {
            if (!result.ok && self)
            {
                ++self->m_impl->refused;
            }
            landed(result.ok ? result.bytesFreed : 0u);
        });
    }
    if (unlistedToo)
    {
        impl.unlisted.remove(landed);
    }
}

} // namespace an::ui
