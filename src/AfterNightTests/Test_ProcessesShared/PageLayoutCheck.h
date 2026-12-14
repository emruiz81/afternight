// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// A family's process held to its page: in its column at 600 px of height and at the height a 1536 x 864 window's
/// centre leaves, in both densities of the Observatory look, every control is in the column and reached by Tab - none
/// left beside the preview in the canvas, whose view takes it whole - Target image and Channel lead the body, no group
/// is left empty, no button box is left among the controls (the window's buttons are the footer's), the rows lie
/// together at the body's top with the room it has to spare under them, nothing lies past the body's end or under its
/// footer and, where the platform measures text as the interface does, nothing in the body lies past the column's side
/// or closer to it than the interface's smallest gap; and the same parameters applied through the page give the
/// window's result, whether it lands in the target or in a new image.
///
/// Whether nothing is clipped depends on how wide text is, and the suites' own platform draws text in a box font about
/// twice the interface's width: there the case asserts what holds whatever the font and is reported skipped for the
/// rest. Started under the native platform (`QT_QPA_PLATFORM=windows`, the pages kept off the screen) it measures text
/// as the interface does, as a stage's gate measures the pages.

#include "Test_ProcessesShared/ObservatoryWindowCheck.h"

#include "components/AnReadoutGrid.h"
#include "controls/ImageProcessControl.h"
#include "controls/ImageRTPreviewControl.h"
#include "controls/ProcessPageLayout.h"
#include "controls/TopLevelProcessBaseControl.h"
#include "fixtures/common/FixtureImage.h"
#include "fixtures/engine/EngineFixtureAdapter.h"

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QButtonGroup>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPoint>
#include <QProgressBar>
#include <QRect>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSpinBox>
#include <QString>
#include <QStringList>

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace an::tests::processes::shared
{

/// The height a page is held to first: a short window's, where the body scrolls under most controls. The second is the
/// centre a 1536 x 864 window leaves, where the body has room to spare under all but the longest.
inline constexpr int kPageCheckHeight = 600;

/// Whether a widget is a control a person reaches by Tab: a button, a field, a choice, a slider or a spin box.
[[nodiscard]] inline bool isTabControl(const QWidget& widget)
{
    return qobject_cast<const QAbstractButton*>(&widget) != nullptr ||
           qobject_cast<const QAbstractSpinBox*>(&widget) != nullptr ||
           qobject_cast<const QComboBox*>(&widget) != nullptr ||
           qobject_cast<const QAbstractSlider*>(&widget) != nullptr ||
           qobject_cast<const QLineEdit*>(&widget) != nullptr;
}

/// Whether a checkable button is reached by Tab as a member of its exclusive group. Qt makes such a group one Tab stop:
/// once a member takes the focus the others lose their Tab focus, and the arrow keys move between them from the one
/// Tab reaches.
[[nodiscard]] inline bool reachedThroughItsGroup(const QWidget& widget, const QSet<const QWidget*>& chain)
{
    const auto* const button = qobject_cast<const QAbstractButton*>(&widget);
    if (button == nullptr || !button->isCheckable())
    {
        return false;
    }
    QList<QAbstractButton*> members;
    if (const QButtonGroup* const group = button->group(); group != nullptr && group->exclusive())
    {
        members = group->buttons();
    }
    else if (button->autoExclusive() && button->parentWidget() != nullptr)
    {
        members = button->parentWidget()->findChildren<QAbstractButton*>(Qt::FindDirectChildrenOnly);
    }
    for (const QAbstractButton* member : members)
    {
        if (member != button && chain.contains(member))
        {
            return true;
        }
    }
    return false;
}

/// Whether a widget is a part of a view - its scroll bars, its own toolbar - which the canvas holds with the preview.
[[nodiscard]] inline bool partOfAView(const QWidget& widget, const QWidget& canvas)
{
    for (const QWidget* at = &widget; at != nullptr && at != &canvas; at = at->parentWidget())
    {
        if (dynamic_cast<const ImageViewControl*>(at) != nullptr)
        {
            return true;
        }
    }
    return false;
}

/// Whether a widget of a column's body is seen whole - a text, a control, a chart, a table, a grid of read-outs - with
/// nothing inside it laid out apart. A grid of read-outs has no meta-object of its own, so it is known by its type.
[[nodiscard]] inline bool isSeenWhole(const QWidget& widget)
{
    return qobject_cast<const QLabel*>(&widget) != nullptr || isTabControl(widget) ||
           qobject_cast<const QAbstractScrollArea*>(&widget) != nullptr ||
           qobject_cast<const QProgressBar*>(&widget) != nullptr ||
           dynamic_cast<const an::ui::AnReadoutGrid*>(&widget) != nullptr;
}

/// Whether a widget is a plain container, which lays out what it holds and paints nothing.
[[nodiscard]] inline bool isPlainWidget(const QWidget& widget)
{
    return QString::fromLatin1(widget.metaObject()->className()) == QLatin1String("QWidget");
}

/// A widget a person sees of a column's body, and whether it scrolls inside a scroll area of the controls rather than
/// with the body.
struct SeenWidget
{
    const QWidget* widget = nullptr;
    bool scrollsApart = false;
};

/// The widgets a person sees of what a widget holds, each whole: down from it, the first seen whole on each path, and a
/// widget that shows nothing inside it but paints itself - a chart, a line - never a plain container, which paints
/// nothing. A scroll area of the controls that holds a plain container of controls is looked into, what it holds
/// scrolling apart.
inline void collectSeen(const QWidget& at, const QWidget& content, std::vector<SeenWidget>& seen,
                        const bool scrollsApart = false)
{
    for (const QObject* child : at.children())
    {
        const auto* const widget = qobject_cast<const QWidget*>(child);
        if (widget == nullptr || widget->isWindow() || !widget->isVisibleTo(&content) || widget->width() <= 0 ||
            widget->height() <= 0)
        {
            continue;
        }
        if (const auto* const area = qobject_cast<const QScrollArea*>(widget);
            area != nullptr && area->widget() != nullptr && isPlainWidget(*area->widget()))
        {
            const std::size_t before = seen.size();
            collectSeen(*area->widget(), content, seen, true);
            if (seen.size() == before)
            {
                seen.push_back(SeenWidget{widget, scrollsApart});
            }
            continue;
        }
        if (isSeenWhole(*widget))
        {
            seen.push_back(SeenWidget{widget, scrollsApart});
            continue;
        }
        const std::size_t before = seen.size();
        collectSeen(*widget, content, seen, scrollsApart);
        if (seen.size() == before && !isPlainWidget(*widget))
        {
            seen.push_back(SeenWidget{widget, scrollsApart});
        }
    }
}

/// What a widget shows, in the coordinates of the content it lies in: a label's text where the label's alignment sets
/// it - a label given more height than its text holds the text in its middle - and any other widget's rectangle.
[[nodiscard]] inline QRect shownIn(const QWidget& widget, const QWidget& content)
{
    const QPoint at = widget.mapTo(&content, QPoint(0, 0));
    const auto* const label = qobject_cast<const QLabel*>(&widget);
    if (label == nullptr || label->text().isEmpty())
    {
        return QRect(at, widget.size());
    }
    const QRect inside = label->contentsRect();
    const int needed = label->wordWrap() ? label->heightForWidth(label->width()) : label->sizeHint().height();
    const int text = (std::min)(inside.height(), needed);
    const Qt::Alignment alignment = label->alignment();
    int top = inside.top();
    if ((alignment & Qt::AlignBottom) != 0)
    {
        top = inside.bottom() + 1 - text;
    }
    else if ((alignment & Qt::AlignTop) == 0)
    {
        top = inside.top() + (inside.height() - text) / 2;
    }
    return QRect(at.x() + inside.x(), at.y() + top, inside.width(), text);
}

/// A widget of a column as a failure names it: its object name, or its class, and its text when it says one.
[[nodiscard]] inline QString seenName(const QWidget& widget)
{
    QString name =
        widget.objectName().isEmpty() ? QString::fromLatin1(widget.metaObject()->className()) : widget.objectName();
    QString text;
    if (const auto* const label = qobject_cast<const QLabel*>(&widget))
    {
        text = label->text();
    }
    else if (const auto* const button = qobject_cast<const QAbstractButton*>(&widget))
    {
        text = button->text();
    }
    if (!text.isEmpty())
    {
        name += QStringLiteral(" \"%1\"").arg(text.left(32));
    }
    return name;
}

/// What a page's column shows of its rows that a person sees as laid out wrong, each said with the widgets and the
/// pixels it is found at.
struct ColumnRows
{
    /// Room between two rows that no row holds, wider than the column's parts leave: the body's spare height laid among
    /// the rows - between a label and what it labels - rather than under them, and room under a section's header for a
    /// title the header says.
    QStringList bands;

    /// What lies closer to the column's side than the interface's smallest gap: a row whose margin gave way whole.
    QStringList atTheSide;

    /// What lies past the body's end, where scrolling never brings it, and a footer laid over the body.
    QStringList underTheFooter;
};

/// Whether a widget is a section's header: what a page made of a group of the controls opens and closes by it.
[[nodiscard]] inline bool isSectionHeader(const QWidget& widget)
{
    return widget.objectName() == QLatin1String("anCollapsibleSectionToggle");
}

/// Whether a widget lies in a scroll area of the controls, below the body's content: it scrolls apart from the body.
[[nodiscard]] inline bool scrollsInsideTheBody(const QWidget& widget, const QWidget& content)
{
    for (const QWidget* at = widget.parentWidget(); at != nullptr && at != &content; at = at->parentWidget())
    {
        if (qobject_cast<const QAbstractScrollArea*>(at) != nullptr)
        {
            return true;
        }
    }
    return false;
}

/// Measures a page's column as it is shown now.
[[nodiscard]] inline ColumnRows measureColumnRows(const an::ui::ProcessPageLayout& page)
{
    ColumnRows rows;
    const an::ui::DesignTokens& t = an::ui::tokens();
    const QWidget& content = *page.bodyContent();
    std::vector<SeenWidget> seen;
    collectSeen(content, content, seen);
    // The rows that scroll with the body, top first. A group's title is a row of its own, painted by the group, and so
    // is a checkable group's check box, which stands where a title would.
    std::vector<std::pair<QRect, const QWidget*>> shown;
    for (const SeenWidget& one : seen)
    {
        if (!one.scrollsApart)
        {
            shown.emplace_back(shownIn(*one.widget, content), one.widget);
        }
    }
    for (const QGroupBox* group : content.findChildren<QGroupBox*>())
    {
        if (group->isVisibleTo(&content) && (!group->title().isEmpty() || group->isCheckable()) &&
            !scrollsInsideTheBody(*group, content))
        {
            shown.emplace_back(
                QRect(group->mapTo(&content, QPoint(0, 0)), QSize(group->width(), group->fontMetrics().height())),
                group);
        }
    }
    std::sort(shown.begin(), shown.end(),
              [](const auto& left, const auto& right) { return left.first.top() < right.first.top(); });

    // Wherever nothing is shown across the column's width, two rows lie apart. Under a section's header the room is the
    // gap of the column's parts and a padding; between two rows, as much again; over a header, a section's padding too.
    const int partsGap = t.metrics.pad + t.metrics.gap;
    int lowest = -1;
    const QWidget* lowestWidget = nullptr;
    for (const auto& [rect, widget] : shown)
    {
        const int gap = rect.top() - lowest - 1;
        if (lowestWidget != nullptr && gap > 0)
        {
            const bool underAHeader = isSectionHeader(*lowestWidget);
            const bool overAHeader = isSectionHeader(*widget);
            const int widest = underAHeader ? partsGap : (overAHeader ? 3 * partsGap : 2 * partsGap);
            if (gap > widest)
            {
                const char* const where =
                    underAHeader ? "under a section's header " : (overAHeader ? "over a header " : "");
                rows.bands.append(QStringLiteral("%1 px %2between %3 and %4")
                                      .arg(gap)
                                      .arg(QString::fromLatin1(where), seenName(*lowestWidget), seenName(*widget)));
            }
        }
        if (rect.bottom() > lowest)
        {
            lowest = rect.bottom();
            lowestWidget = widget;
        }
    }

    // Nothing lies closer to the column's side than the interface's smallest gap: a margin that gives way to controls a
    // little wider than the column leaves at least that.
    const int viewport = page.body()->viewport()->width();
    const int least = t.spacing.xs;
    for (const SeenWidget& one : seen)
    {
        const QRect whole(one.widget->mapTo(&content, QPoint(0, 0)), one.widget->size());
        const int left = whole.left();
        const int right = viewport - whole.right() - 1;
        if (left < least || right < least)
        {
            rows.atTheSide.append(QStringLiteral("%1 at %2 px from the left and %3 px from the right")
                                      .arg(seenName(*one.widget))
                                      .arg(left)
                                      .arg(right));
        }
    }

    // Everything the body holds is where scrolling brings it, and the footer lies under the body, not over it.
    const QWidget* const column = page.column();
    const int bodyBottom = page.body()->mapTo(column, QPoint(0, page.body()->height())).y();
    const int footerTop = page.footer()->mapTo(column, QPoint(0, 0)).y();
    if (page.footer()->isVisibleTo(column) && footerTop < bodyBottom)
    {
        rows.underTheFooter.append(QStringLiteral("the footer's top at %1 px lies over the body, which ends at %2 px")
                                       .arg(footerTop)
                                       .arg(bodyBottom));
    }
    for (const auto& [rect, widget] : shown)
    {
        const QRect whole(widget->mapTo(&content, QPoint(0, 0)), widget->size());
        if (whole.bottom() >= content.height())
        {
            rows.underTheFooter.append(QStringLiteral("%1 ends at %2 px, past the body's end at %3 px")
                                           .arg(seenName(*widget))
                                           .arg(whole.bottom() + 1)
                                           .arg(content.height()));
        }
    }

    return rows;
}

/// The process a launch took into a page; null when none was.
[[nodiscard]] inline TopLevelProcessBaseControl* launchedPage(const std::string& descriptorId, ImageViewControl& target)
{
    QWidget* const opened = launchWindowOf(descriptorId, target);
    auto* const process = dynamic_cast<TopLevelProcessBaseControl*>(opened);
    return process != nullptr && process->pageLayout() != nullptr ? process : nullptr;
}

/// Holds a descriptor's page to its column at both heights in both densities: a preview page, or a mirror page when
/// `surface` says so. Answers whether text was measured, so the case knows whether everything it holds was asserted.
inline bool expectPageFitsItsColumn(const std::string& descriptorId, ImageViewControl& target,
                                    ProcessTestContext& context,
                                    an::ui::ProcessSurface surface = an::ui::ProcessSurface::PreviewPage)
{
    using an::ui::testing::ObservatoryLook;
    using an::ui::testing::observatoryLooks;
    using an::ui::testing::ObservatoryStyleScope;
    const an::ui::process_registry::ProcessDescriptor* const descriptor = registered(descriptorId);
    EXPECT_NE(descriptor, nullptr) << descriptorId;
    if (descriptor == nullptr)
    {
        return false;
    }
    EXPECT_EQ(descriptor->surface, surface) << descriptorId << " is a page of its kind";
    const bool measured = textIsMeasured();
    // Each density at each height: a short window's, then the centre a 1536 x 864 window leaves.
    std::vector<std::pair<int, const ObservatoryLook*>> pages;
    for (const int height : {kPageCheckHeight, PagePresenter::kCentre.height()})
    {
        pages.emplace_back(height, &observatoryLooks()[0]);
        pages.emplace_back(height, &observatoryLooks()[3]);
    }
    for (const auto& [height, look] : pages)
    {
        SCOPED_TRACE(std::string(look->name) + ", " + std::to_string(height) + " px high");
        const ObservatoryStyleScope scope(*look);
        PagePresenter presenter(QSize(PagePresenter::kCentre.width(), height));
        context.presenter = &presenter;
        TopLevelProcessBaseControl* const process = launchedPage(descriptorId, target);
        EXPECT_NE(process, nullptr) << descriptorId << " opened as a page";
        if (process == nullptr)
        {
            context.presenter = nullptr;
            continue;
        }
        pumpQuietly();
        an::ui::ProcessPageLayout* const page = process->pageLayout();
        EXPECT_EQ(page->columnWidth(),
                  an::ui::pageColumnWidth(descriptor->columnWidth, PagePresenter::kCentre.width()));
        EXPECT_EQ(page->body()->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff) << "no horizontal scroll bar";

        // Every control of the column is reached by Tab: it is in the window's focus chain and takes the focus by Tab.
        QSet<const QWidget*> chain;
        QWidget* const first = page->column();
        for (QWidget* at = first->nextInFocusChain(); at != nullptr && at != first; at = at->nextInFocusChain())
        {
            if ((at->focusPolicy() & Qt::TabFocus) != 0 && at->isEnabled() && at->isVisibleTo(process))
            {
                chain.insert(at);
            }
        }
        QStringList unreached;
        for (QWidget* widget : page->column()->findChildren<QWidget*>())
        {
            if (!widget->isVisibleTo(process) || !widget->isEnabled() || !isTabControl(*widget) ||
                widget->focusPolicy() == Qt::NoFocus)
            {
                continue;
            }
            if (!chain.contains(widget) && !chain.contains(widget->focusProxy()) &&
                !reachedThroughItsGroup(*widget, chain))
            {
                unreached.append(widgetPath(*widget, *process));
            }
        }
        EXPECT_TRUE(unreached.isEmpty()) << "not reached by Tab: "
                                         << unreached.join(QStringLiteral(", ")).toStdString();

        // Every control is in the column: none is left beside the preview in the canvas.
        QStringList inCanvas;
        for (QWidget* widget : page->canvas()->findChildren<QWidget*>())
        {
            if (widget->isVisibleTo(process) && isTabControl(*widget) && !partOfAView(*widget, *page->canvas()))
            {
                inCanvas.append(widgetPath(*widget, *process));
            }
        }
        EXPECT_TRUE(inCanvas.isEmpty()) << "left in the canvas: " << inCanvas.join(QStringLiteral(", ")).toStdString();

        // The view takes the whole canvas: no band of the canvas lies along one of its edges.
        if (const ImageViewControl* const view = page->previewView(); view != nullptr && view->isVisibleTo(process))
        {
            const QRect shown(view->mapTo(page->canvas(), QPoint(0, 0)), view->size());
            const QRect canvas = page->canvas()->rect();
            EXPECT_EQ(shown, canvas) << "the view lies at " << shown.x() << ", " << shown.y() << ", " << shown.width()
                                     << " x " << shown.height() << " in a canvas of " << canvas.width() << " x "
                                     << canvas.height();
        }

        // Target image and Channel lead the body, outside every group of the controls; and no group is left empty.
        const an::ui::ProcessStandardParts& parts = page->parts();
        for (const QComboBox* selector : {parts.targetSelector, parts.channelSelector})
        {
            if (selector == nullptr || !selector->isVisibleTo(process))
            {
                continue;
            }
            const QGroupBox* group = nullptr;
            for (const QWidget* at = selector->parentWidget(); at != nullptr && group == nullptr;
                 at = at->parentWidget())
            {
                group = qobject_cast<const QGroupBox*>(at);
            }
            EXPECT_EQ(group, nullptr) << widgetPath(*selector, *process).toStdString()
                                      << " is left in a group of the controls";
        }
        if (surface == an::ui::ProcessSurface::MirrorPage)
        {
            // The canvas is a view of the target, which the process works on.
            const auto* const mirrored = dynamic_cast<const ImageProcessControl*>(process);
            EXPECT_NE(mirrored, nullptr);
            EXPECT_NE(page->previewView(), nullptr) << "the canvas shows the target";
            if (mirrored != nullptr)
            {
                EXPECT_EQ(mirrored->interactionView(), page->previewView());
            }
            EXPECT_FALSE(page->toggles()->isVisibleTo(process)) << "a mirror page has no toggles";
        }
        QStringList empty;
        for (const QGroupBox* group : page->bodyContent()->findChildren<QGroupBox*>())
        {
            if (!group->isVisibleTo(process))
            {
                continue;
            }
            bool holdsSomething = false;
            for (const QWidget* child : group->findChildren<QWidget*>())
            {
                holdsSomething = holdsSomething || child->isVisibleTo(group);
            }
            if (!holdsSomething)
            {
                empty.append(widgetPath(*group, *process));
            }
        }
        EXPECT_TRUE(empty.isEmpty()) << "groups left empty: " << empty.join(QStringLiteral(", ")).toStdString();

        // The window's buttons are the footer's: no button box is left among the controls.
        QStringList boxes;
        for (const QDialogButtonBox* box : page->bodyContent()->findChildren<QDialogButtonBox*>())
        {
            if (box->isVisibleTo(process))
            {
                boxes.append(widgetPath(*box, *process));
            }
        }
        EXPECT_TRUE(boxes.isEmpty()) << "button boxes left in the body: "
                                     << boxes.join(QStringLiteral(", ")).toStdString();

        if (measured)
        {
            // Nothing in the body lies past the column's side.
            const int viewport = page->body()->viewport()->width();
            EXPECT_LE(page->bodyContent()->minimumSizeHint().width(), viewport)
                << "the controls are wider than the column";
            QStringList clipped;
            for (QWidget* widget : page->bodyContent()->findChildren<QWidget*>())
            {
                if (!widget->isVisibleTo(page->bodyContent()) || widget->size().isEmpty())
                {
                    continue;
                }
                const QPoint at = widget->mapTo(page->bodyContent(), QPoint(0, 0));
                if (at.x() < 0 || at.x() + widget->width() > viewport)
                {
                    clipped.append(QStringLiteral("%1 at %2 + %3 in %4")
                                       .arg(widgetPath(*widget, *process))
                                       .arg(at.x())
                                       .arg(widget->width())
                                       .arg(viewport));
                }
            }
            EXPECT_TRUE(clipped.isEmpty()) << "clipped sideways: " << clipped.join(QStringLiteral("; ")).toStdString();
            EXPECT_LE(page->footer()->minimumSizeHint().width(), page->columnWidth()) << "the footer fits its column";
        }

        // The rows lie together at the body's top, the room it has to spare under them; none lies where scrolling
        // never brings it or under the footer; and, where text is measured, none lies closer to the column's side
        // than the interface's smallest gap.
        pumpQuietly();
        pumpQuietly();
        const ColumnRows rows = measureColumnRows(*page);
        EXPECT_TRUE(rows.bands.isEmpty()) << "rows apart: " << rows.bands.join(QStringLiteral("; ")).toStdString();
        EXPECT_TRUE(rows.underTheFooter.isEmpty())
            << "out of reach: " << rows.underTheFooter.join(QStringLiteral("; ")).toStdString();
        if (measured)
        {
            EXPECT_TRUE(rows.atTheSide.isEmpty())
                << "at the column's side: " << rows.atTheSide.join(QStringLiteral("; ")).toStdString();
        }
        closeOpenedProcessWindows();
        context.presenter = nullptr;
    }
    return measured;
}

/// Nudges a process's parameters as a person does: its first spin box that can step up, three steps; with none, its
/// first slider a tenth of its range. The same in a window and in a page, whose widgets are made in the same order.
inline void nudgeParameters(QWidget& process)
{
    for (QAbstractSpinBox* box : process.findChildren<QAbstractSpinBox*>())
    {
        const auto* const whole = qobject_cast<const QSpinBox*>(box);
        const auto* const real = qobject_cast<const QDoubleSpinBox*>(box);
        const bool canStepUp = (whole != nullptr && whole->value() < whole->maximum()) ||
                               (real != nullptr && real->value() < real->maximum());
        if (box->isEnabled() && box->isVisibleTo(&process) && canStepUp)
        {
            box->stepBy(3);
            pumpQuietly();
            return;
        }
    }
    for (QAbstractSlider* slider : process.findChildren<QAbstractSlider*>())
    {
        if (slider->isEnabled() && slider->isVisibleTo(&process) && slider->maximum() > slider->minimum())
        {
            slider->setValue(slider->value() + (slider->maximum() - slider->minimum()) / 10);
            pumpQuietly();
            return;
        }
    }
}

/// How a family applies its process: the parameters it sets, and where the result lands.
struct PageApply
{
    /// Sets the process's parameters as a person sets them; `nudgeParameters` when empty.
    std::function<void(ImageRTPreviewControl&)> configure;

    /// Whether the result is a new image beside the target, rather than a step of the target's history.
    bool resultIsANewImage = false;

    /// Whether the process draws its result at random, each dialog from a seed of its own: the two results are then
    /// held to the target's shape and to each having changed it, rather than to the same samples.
    bool drawsAtRandom = false;
};

/// Applies a descriptor's process with its parameters set in a window of its own and, over a second target of the
/// same image, through its page; holds the two results to be the same, sample for sample. A process that closes after
/// its run may close in either.
inline void expectPageAppliesAsTheWindow(const std::string& descriptorId, ProcessTestContext& context,
                                         const std::function<ViewHandle()>& makeTarget, const PageApply& how = {})
{
    std::optional<an::tests::fixtures::FixtureSamples> original;
    const auto applyIn = [&](const bool asPage) -> std::optional<an::tests::fixtures::FixtureSamples> {
        ViewHandle target = makeTarget();
        EXPECT_NE(target, nullptr);
        if (target == nullptr)
        {
            return std::nullopt;
        }
        if (!original.has_value())
        {
            if (const std::shared_ptr<const an::consumer::ImageAsset> asset = target->document().asset())
            {
                std::string error;
                original = an::tests::fixtures::engine::readAssetSamples(*asset, error);
                EXPECT_TRUE(original.has_value()) << error;
            }
        }
        context.addViewControl(target.get());
        context.setActiveImageViewControl(target.get());
        PagePresenter presenter;
        presenter.adopting = asPage;
        context.presenter = &presenter;
        QWidget* const opened = launchWindowOf(descriptorId, *target);
        const QPointer<ImageRTPreviewControl> process = dynamic_cast<ImageRTPreviewControl*>(opened);
        EXPECT_NE(process, nullptr) << descriptorId;
        std::optional<an::tests::fixtures::FixtureSamples> samples;
        const auto settled = [&process]() { return process.isNull() || process->isProcessIdle(); };
        if (process != nullptr)
        {
            EXPECT_EQ(process->hasPageLayout(), asPage);
            (void)pumpUntil(settled);
            if (how.configure)
            {
                how.configure(*process);
            }
            else
            {
                nudgeParameters(*process);
            }
            (void)pumpUntil(settled);
            const std::size_t steps = target->viewHistory() != nullptr ? target->viewHistory()->steps().current : 0u;
            const std::size_t made = context.madeViews.size();
            process->applyProcess();
            (void)pumpUntil(settled);
            (void)pumpUntil([&target]() { return target->isWorkIdle(); });
            const char* const where = asPage ? "in a page" : "in a window";
            std::shared_ptr<const an::consumer::ImageAsset> asset;
            if (how.resultIsANewImage)
            {
                EXPECT_EQ(context.madeViews.size(), made + 1u) << "the Apply ran " << where << " and made one image";
                if (context.madeViews.size() == made + 1u)
                {
                    ImageViewControl* const result = context.madeViews.back();
                    (void)pumpUntil([result]() { return result->isWorkIdle(); });
                    asset = result->document().asset();
                }
            }
            else
            {
                EXPECT_EQ(target->viewHistory()->steps().current, steps + 1u) << "the Apply ran " << where;
                asset = target->document().asset();
            }
            if (asset != nullptr)
            {
                std::string error;
                samples = an::tests::fixtures::engine::readAssetSamples(*asset, error);
                EXPECT_TRUE(samples.has_value()) << error;
            }
        }
        closeOpenedProcessWindows();
        context.presenter = nullptr;
        context.removeViewControl(target.get(), false);
        return samples;
    };
    const std::optional<an::tests::fixtures::FixtureSamples> window = applyIn(false);
    const std::optional<an::tests::fixtures::FixtureSamples> page = applyIn(true);
    ASSERT_TRUE(window.has_value() && page.has_value());
    if (!how.drawsAtRandom)
    {
        EXPECT_TRUE(an::tests::fixtures::sameSamples(*window, *page))
            << descriptorId << ": the page's result is the window's";
        return;
    }
    ASSERT_TRUE(original.has_value());
    for (const an::tests::fixtures::FixtureSamples* result : {&*window, &*page})
    {
        EXPECT_EQ(result->width(), original->width());
        EXPECT_EQ(result->height(), original->height());
        EXPECT_EQ(result->channelCount(), original->channelCount());
        EXPECT_FALSE(an::tests::fixtures::sameSamples(*result, *original)) << descriptorId << " changed the image";
    }
}

/// How a family applies a process of a mirror page: what it sets as a person sets it, and where the result lands.
struct MirrorApply
{
    /// Sets the process's parameters as a person sets them; nothing when empty.
    std::function<void(QWidget&)> configure;

    /// Whether the result is new images beside the target - every one compared - rather than a step of the target's
    /// history.
    bool resultIsANewImage = false;
};

/// Whether a process of no preview has ended its run: no run on its way and its target's work landed.
[[nodiscard]] inline bool mirrorRunEnded(const QPointer<ImageProcessControl>& process, ImageViewControl& target)
{
    return (process.isNull() || (process->isRunIdle() && !process->runState().running())) && target.isWorkIdle();
}

/// Applies a descriptor's process of no preview with its parameters set, in a window of its own and, over a second
/// target of the same image, through its mirror page, each by its primary button as soon as it is offered; holds the
/// two results to be the same, sample for sample - the target's next step, or every image the run made. A process that
/// closes after its run may close in either.
inline void expectMirrorPageAppliesAsTheWindow(const std::string& descriptorId, ProcessTestContext& context,
                                               const std::function<ViewHandle()>& makeTarget,
                                               const MirrorApply& how = {})
{
    using Samples = std::vector<an::tests::fixtures::FixtureSamples>;
    const auto applyIn = [&](const bool asPage) -> std::optional<Samples> {
        ViewHandle target = makeTarget();
        EXPECT_NE(target, nullptr);
        if (target == nullptr)
        {
            return std::nullopt;
        }
        context.addViewControl(target.get());
        context.setActiveImageViewControl(target.get());
        PagePresenter presenter;
        presenter.adopting = asPage;
        context.presenter = &presenter;
        QWidget* const opened = launchWindowOf(descriptorId, *target);
        const QPointer<ImageProcessControl> process = dynamic_cast<ImageProcessControl*>(opened);
        EXPECT_NE(process, nullptr) << descriptorId;
        std::optional<Samples> samples;
        if (process != nullptr)
        {
            const char* const where = asPage ? "in a page" : "in a window";
            EXPECT_EQ(process->hasPageLayout(), asPage) << where;
            pumpQuietly();
            if (how.configure)
            {
                how.configure(*process);
                pumpQuietly();
            }
            const std::size_t steps = target->viewHistory() != nullptr ? target->viewHistory()->steps().current : 0u;
            const std::size_t made = context.madeViews.size();
            EXPECT_TRUE(pumpUntil([&process]() { return process.isNull() || process->triggerPrimaryAction(); }))
                << "the primary button is offered " << where;
            EXPECT_TRUE(pumpUntil([&]() { return mirrorRunEnded(process, *target); }));
            pumpQuietly();
            Samples results;
            std::vector<std::shared_ptr<const an::consumer::ImageAsset>> assets;
            if (how.resultIsANewImage)
            {
                EXPECT_GT(context.madeViews.size(), made) << "the Apply ran " << where << " and made images";
                for (std::size_t index = made; index < context.madeViews.size(); ++index)
                {
                    ImageViewControl* const result = context.madeViews[index];
                    (void)pumpUntil([result]() { return result->isWorkIdle(); });
                    assets.push_back(result->document().asset());
                }
            }
            else
            {
                EXPECT_EQ(target->viewHistory()->steps().current, steps + 1u) << "the Apply ran " << where;
                assets.push_back(target->document().asset());
            }
            for (const std::shared_ptr<const an::consumer::ImageAsset>& asset : assets)
            {
                if (asset == nullptr)
                {
                    continue;
                }
                std::string error;
                std::optional<an::tests::fixtures::FixtureSamples> read =
                    an::tests::fixtures::engine::readAssetSamples(*asset, error);
                EXPECT_TRUE(read.has_value()) << error;
                if (read.has_value())
                {
                    results.push_back(std::move(*read));
                }
            }
            samples = std::move(results);
        }
        closeOpenedProcessWindows();
        context.presenter = nullptr;
        context.removeViewControl(target.get(), false);
        return samples;
    };
    const std::optional<Samples> window = applyIn(false);
    const std::optional<Samples> page = applyIn(true);
    ASSERT_TRUE(window.has_value() && page.has_value());
    ASSERT_FALSE(window->empty()) << descriptorId << " made a result";
    ASSERT_EQ(window->size(), page->size()) << descriptorId << ": the page made what the window made";
    for (std::size_t index = 0u; index < window->size(); ++index)
    {
        EXPECT_TRUE(an::tests::fixtures::sameSamples((*window)[index], (*page)[index]))
            << descriptorId << ": the page's result " << index << " is the window's";
    }
}

/// Launches a descriptor's process of no preview over a target - an image or a sequence - as a mirror page with its
/// parameters set, presses its primary button while every worker is held, so its run waits with its state on the page,
/// and presses the page's Cancel. Holds that no progress window opened; that the run was running, its frames counted
/// apart over a sequence, with the page's Cancel offered; and that the run ended stopped, quietly, with the target as
/// it was - the same document and sequence, no history step, no view made.
inline void expectMirrorPageRunStopsAtItsCancel(const std::string& descriptorId, ProcessTestContext& context,
                                                ImageViewControl& target,
                                                const std::function<void(QWidget&)>& configure = {})
{
    context.setActiveImageViewControl(&target);
    PagePresenter presenter;
    context.presenter = &presenter;
    const QPointer<ImageProcessControl> process =
        dynamic_cast<ImageProcessControl*>(launchWindowOf(descriptorId, target));
    EXPECT_NE(process, nullptr) << descriptorId;
    an::ui::ProcessPageLayout* const page = process != nullptr ? process->pageLayout() : nullptr;
    EXPECT_NE(page, nullptr) << descriptorId << " is a page";
    if (process != nullptr && page != nullptr)
    {
        pumpQuietly();
        if (configure)
        {
            configure(*process);
            pumpQuietly();
        }
        EXPECT_TRUE(pumpUntil([&]() { return mirrorRunEnded(process, target); }));
        const bool sequence = target.isSequence();
        const std::optional<an::ui::DocumentSequence> shown = target.document().sequence();
        const an::ui::DocumentRevision revision = target.document().revision();
        const std::size_t steps = target.viewHistory() != nullptr ? target.viewHistory()->steps().current : 0u;
        const std::size_t made = context.madeViews.size();
        const int errors = context.errorCount();
        const ProgressWindowsShown windows;
        {
            PoolHold hold;
            EXPECT_TRUE(hold.held());
            EXPECT_TRUE(process->triggerPrimaryAction()) << descriptorId << ": the primary button is offered";
            pumpQuietly();
            EXPECT_TRUE(process->runState().running()) << descriptorId;
            EXPECT_EQ(process->runState().sequence, sequence) << descriptorId << ": a sequence's frames counted apart";
            EXPECT_EQ(page->runBars(), sequence ? 2 : 1) << descriptorId;
            EXPECT_TRUE(page->cancelButton()->isVisible()) << descriptorId << ": the page's Cancel is offered";
            EXPECT_TRUE(page->cancelButton()->isEnabled()) << descriptorId;
            // The footer says what the process's own buttons say, during the run as before it.
            for (QDialogButtonBox* const box : process->findChildren<QDialogButtonBox*>())
            {
                if (box->window() != process->window())
                {
                    continue;
                }
                for (QAbstractButton* const own : box->buttons())
                {
                    const QAbstractButton* const footer = page->footerButton(box->standardButton(own));
                    if (footer != nullptr)
                    {
                        EXPECT_EQ(footer->text(), own->text()) << descriptorId << ": the footer says another button";
                    }
                }
            }
            page->cancelButton()->click();
        }
        EXPECT_TRUE(pumpUntil([&]() { return mirrorRunEnded(process, target); })) << descriptorId;
        pumpQuietly();
        EXPECT_EQ(windows.count(), 0) << descriptorId << ": no progress window on a page";
        if (process != nullptr)
        {
            EXPECT_EQ(process->runState().phase, an::ui::ProcessRunState::Phase::Cancelled)
                << descriptorId << ": the page's Cancel stopped the run";
        }
        EXPECT_EQ(target.document().revision(), revision) << descriptorId << ": the target is as it was";
        EXPECT_EQ(target.document().sequence().has_value(), shown.has_value());
        if (shown.has_value() && target.document().sequence().has_value())
        {
            EXPECT_EQ(target.document().sequence()->sourcePath, shown->sourcePath)
                << descriptorId << ": the view shows the sequence it was opened on";
        }
        if (target.viewHistory() != nullptr)
        {
            EXPECT_EQ(target.viewHistory()->steps().current, steps) << descriptorId << ": no history step";
        }
        EXPECT_EQ(context.madeViews.size(), made) << descriptorId << ": no view made";
        EXPECT_EQ(context.errorCount(), errors) << descriptorId << ": a stop the person asked for is quiet";
    }
    closeOpenedProcessWindows();
    context.presenter = nullptr;
}

} // namespace an::tests::processes::shared
