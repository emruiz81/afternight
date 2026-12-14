// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "pages/FloatingImagesPage.h"

#include "controls/ImageViewControl.h"
#include "theme/ComponentParts.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QShowEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace an::ui::observatory
{

FloatingImagesPage::FloatingImagesPage(Dependencies dependencies, QWidget* parent)
    : QWidget(parent), m_dependencies(std::move(dependencies))
{
    setObjectName(QStringLiteral("observatoryFloatingImagesPage"));
    auto* outer = new QVBoxLayout(this);
    outer->addStretch(1);

    auto* column = new QVBoxLayout();
    column->setSpacing(an::ui::parts::kTopBarGap);
    outer->addLayout(column);
    outer->addStretch(1);

    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("floatingImagesTitle"));
    m_title->setAlignment(Qt::AlignHCenter);
    column->addWidget(m_title);

    m_rows = new QVBoxLayout();
    m_rows->setSpacing(an::ui::parts::kTopBarGap);
    column->addLayout(m_rows);

    m_dockAll = new QPushButton(tr("Dock all here"), this);
    m_dockAll->setObjectName(QStringLiteral("dockAllHereButton"));
    connect(m_dockAll, &QPushButton::clicked, this, [this]() {
        if (m_dependencies.dockAll)
        {
            m_dependencies.dockAll();
        }
    });
    column->addWidget(m_dockAll, 0, Qt::AlignHCenter);

    m_hint = new QLabel(this);
    m_hint->setAlignment(Qt::AlignHCenter);
    column->addWidget(m_hint);

    m_openFile = new QPushButton(tr("Open file..."), this);
    m_openFile->setObjectName(QStringLiteral("floatingImagesOpenFileButton"));
    connect(m_openFile, &QPushButton::clicked, this, [this]() {
        if (m_dependencies.openFile)
        {
            m_dependencies.openFile();
        }
    });
    column->addWidget(m_openFile, 0, Qt::AlignHCenter);
    setViews({});
}

void FloatingImagesPage::setViews(const std::vector<ImageViewControl*>& views)
{
    // The rows of images still listed are kept; a row whose image went, or that another image now has the address
    // of, goes.
    std::vector<Row> held = std::move(m_rowsShown);
    m_rowsShown.clear();
    m_views = views;
    for (ImageViewControl* const view : m_views)
    {
        const auto kept = std::find_if(
            held.begin(), held.end(), [view](const Row& row) { return !row.view.isNull() && row.view.data() == view; });
        Row row;
        if (kept != held.end())
        {
            row = *kept;
            held.erase(kept);
        }
        else
        {
            row.view = view;
            row.line = new QWidget(this);
            auto* layout = new QHBoxLayout(row.line);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->setSpacing(an::ui::parts::kTopBarGap);
            row.picture = new QLabel(row.line);
            row.picture->setFixedSize(kPictureSide, kPictureSide);
            row.picture->setAlignment(Qt::AlignCenter);
            layout->addWidget(row.picture);
            row.name = new QLabel(row.line);
            layout->addWidget(row.name, 1);
            row.dockHere = new QPushButton(tr("Dock here"), row.line);
            const QPointer<ImageViewControl> docked(view);
            connect(row.dockHere, &QPushButton::clicked, this, [this, docked]() {
                if (!docked.isNull() && m_dependencies.dockHere)
                {
                    m_dependencies.dockHere(*docked);
                }
            });
            layout->addWidget(row.dockHere);
            takePicture(row);
        }
        row.name->setText(QString::fromUtf8(view->getUniqueName()));
        row.name->setToolTip(row.name->text());
        m_rowsShown.push_back(row);
    }
    for (const Row& gone : held)
    {
        gone.line->hide();
        gone.line->deleteLater();
    }
    // The rows in the order given: laid out again only when it changed.
    bool inOrder = m_rows->count() == static_cast<int>(m_rowsShown.size());
    for (std::size_t index = 0; inOrder && index < m_rowsShown.size(); ++index)
    {
        inOrder = m_rows->itemAt(static_cast<int>(index))->widget() == m_rowsShown[index].line;
    }
    if (!inOrder)
    {
        for (const Row& row : m_rowsShown)
        {
            m_rows->removeWidget(row.line);
        }
        for (const Row& row : m_rowsShown)
        {
            m_rows->addWidget(row.line);
        }
    }

    // Floating images are listed to be docked here; with none the workspace is empty, and an image is dragged here.
    const bool floating = !m_views.empty();
    m_title->setText(floating ? tr("The images of this workspace are floating") : tr("This workspace is empty"));
    m_hint->setText(floating ? tr("or drag a window back here") : tr("or drag an image here"));
    m_dockAll->setVisible(floating);
}

void FloatingImagesPage::takePicture(Row& row)
{
    if (row.view.isNull())
    {
        return;
    }
    const QPixmap shown = row.view->grab();
    if (shown.isNull())
    {
        row.picture->clear();
        return;
    }
    row.picture->setPixmap(shown.scaled(kPictureSide, kPictureSide, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void FloatingImagesPage::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    // What the images show now, once each time the page comes into view.
    for (Row& row : m_rowsShown)
    {
        takePicture(row);
    }
}

const std::vector<ImageViewControl*>& FloatingImagesPage::views() const noexcept
{
    return m_views;
}

QPushButton* FloatingImagesPage::dockHereButton(const ImageViewControl* view) const
{
    for (const Row& row : m_rowsShown)
    {
        if (row.view.data() == view)
        {
            return row.dockHere;
        }
    }
    return nullptr;
}

QString FloatingImagesPage::title() const
{
    return m_title->text();
}

QString FloatingImagesPage::hint() const
{
    return m_hint->text();
}

QPushButton* FloatingImagesPage::dockAllButton() const noexcept
{
    return m_dockAll;
}

QPushButton* FloatingImagesPage::openFileButton() const noexcept
{
    return m_openFile;
}

QString FloatingImagesPage::rowName(const ImageViewControl* view) const
{
    for (const Row& row : m_rowsShown)
    {
        if (row.view.data() == view)
        {
            return row.name->text();
        }
    }
    return {};
}

} // namespace an::ui::observatory
