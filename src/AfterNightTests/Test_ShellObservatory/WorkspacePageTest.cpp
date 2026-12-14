// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// The Observatory workspace as a person uses it: the active view's floating toolbar and history strip, the layout
// icons of 1.1's dock tool bar, the view's and the tab's menus where they are asked for, a view maximized and
// restored with the lock offered again, the page of floating images, the files dropped on the window, and changing
// place with images open, which asks the engine nothing.

#include "ObservatoryWindowCase.h"

#include "chrome/MenuBarOnAlt.h"
#include "chrome/StatusLine.h"
#include "pages/FloatingImagesPage.h"
#include "pages/HomePage.h"
#include "pages/WorkspacePage.h"
#include "workspaces/FloatingViewChrome.h"
#include "workspaces/WorkspaceHost.h"
#include "workspaces/WorkspaceToolbar.h"

#include "actions/ActionCatalogue.h"
#include "actions/ActionIds.h"
#include "actions/ViewMenuBuilder.h"
#include "components/AnFloatingToolbar.h"
#include "components/AnHistoryStrip.h"
#include "components/AnIconRail.h"
#include "controls/IAppContext.h"
#include "controls/ImageViewCompanions.h"
#include "controls/ImageViewControl.h"
#include "controls/ImageViewFiles.h"
#include "controls/ImageViewScrollArea.h"
#include "controls/ImageViewThemeColors.h"
#include "controls/KDDockWidgetsHelper.h"
#include "controls/ViewChrome.h"
#include "core/ApplicationCore.h"
#include "readout/ReadoutController.h"
#include "session/ImageDocument.h"
#include "theme/AnDesignTokens.h"
#include "theme/ComponentParts.h"
#include "views/DockHooks.h"
#include "views/DockLayoutOperations.h"
#include "views/ViewChromeBinder.h"
#include "widgets/ChannelDisplayStrategy.h"
#include "widgets/ImageViewWidget.h"

#include <AfterNightConsumerRuntime/EngineSession.h>
#include <AfterNightConsumerRuntime/ImageAsset.h>
#include <AfterNightEngine/Core/ImageExtent.h>
#include <AfterNightEngine/IO/CodecFormat.h>
#include <AfterNightEngine/Image/AcquisitionMetadata.h>
#include <AfterNightEngine/Image/CodecMetadata.h>
#include <AfterNightEngine/Image/Image.h>
#include <AfterNightEngine/Image/ImageDescriptor.h>
#include <AfterNightEngine/Image/ImageMetadata.h>
#include <AfterNightEngine/Image/OutputIntent.h>

#include <kddockwidgets/DockWidget.h>
#include <kddockwidgets/MainWindow.h>

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QImage>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QStackedWidget>
#include <QThreadPool>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

namespace an::tests::observatory
{
namespace
{

using WorkspacePage = ObservatoryWindowCase;
using LayoutIcons = ObservatoryWindowCase;
using FloatingImagesPage = ObservatoryWindowCase;
using ChangingPlace = ObservatoryWindowCase;
using Timing = ObservatoryWindowCase;

/// Lets the window settle: posted work delivered, the deletions of closed docks done, the layouts applied.
void settle()
{
    for (int round = 0; round < 3; ++round)
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

/// The entries' texts of a menu, separators left out.
[[nodiscard]] QStringList entriesOf(const QMenu& menu)
{
    QStringList texts;
    for (const QAction* action : menu.actions())
    {
        if (action != nullptr && !action->isSeparator())
        {
            texts.append(action->text());
        }
    }
    return texts;
}

/// Reads the next menu that opens, where it opened and its entries, then closes it.
struct ShownMenu
{
    QPoint at;
    QStringList entries;
    bool seen = false;
};

[[nodiscard]] std::shared_ptr<ShownMenu> readTheNextMenu()
{
    auto shown = std::make_shared<ShownMenu>();
    (void)an::tests::app::answerWhenShown([shown](QWidget* widget) {
        auto* const menu = qobject_cast<QMenu*>(widget);
        if (menu == nullptr || !menu->isVisible())
        {
            return false;
        }
        shown->seen = true;
        shown->at = menu->geometry().topLeft();
        shown->entries = entriesOf(*menu);
        menu->close();
        return true;
    });
    return shown;
}

/// A Float32 document of a session, grey or of three channels, each sample `value(x, y, channel)`, carrying `metadata`
/// and shown under `name`; or nothing when it cannot be made.
[[nodiscard]] std::optional<an::ui::ImageDocument>
paintedDocument(const an::consumer::EngineSession& session, const QString& name, const std::uint32_t width,
                const std::uint32_t height, const bool colour,
                const std::function<float(std::uint32_t, std::uint32_t, std::uint32_t)>& value,
                an::ImageMetadata metadata = {})
{
    an::Result<an::consumer::SessionHold> hold = session.hold();
    if (!hold.hasValue())
    {
        return std::nullopt;
    }
    const std::uint32_t channels = colour ? 3u : 1u;
    const std::optional<an::ImageExtent> extent =
        an::ImageExtent::create(width, height, channels, hold->engine().limits());
    if (!extent.has_value())
    {
        return std::nullopt;
    }
    const std::optional<an::ImageDescriptor> descriptor = an::ImageDescriptor::create(
        an::ImageDescriptorRequest{.extent = *extent,
                                   .sampleType = an::SampleType::Float32,
                                   .channelSchema = colour ? an::ChannelSchema::Rgb : an::ChannelSchema::Mono,
                                   .colorSpace = an::ColorSpace::Unspecified,
                                   .numericDomain = an::NumericDomain::NormalizedLinear,
                                   .cfa = an::CfaDescriptor{},
                                   .coordinateOrigin = an::CoordinateOrigin::TopLeft,
                                   .pixelAspectRatio = 1.0});
    if (!descriptor.has_value())
    {
        return std::nullopt;
    }
    an::Result<an::Image<float>> image =
        an::Image<float>::create(hold->engine(), *descriptor, an::StorageArrangement::Planar,
                                 an::StorageInitialization::Zeroed, std::move(metadata));
    if (!image.hasValue())
    {
        return std::nullopt;
    }
    {
        std::optional<an::ImageWriteAccess<float>> access = image->write();
        if (!access.has_value())
        {
            return std::nullopt;
        }
        for (std::uint32_t channel = 0u; channel < channels; ++channel)
        {
            for (std::uint32_t y = 0u; y < height; ++y)
            {
                const auto row = access->view().row(channel, y);
                if (!row.has_value())
                {
                    return std::nullopt;
                }
                for (std::uint32_t x = 0u; x < width; ++x)
                {
                    (*row)[x] = value(x, y, channel);
                }
            }
        }
    }
    an::Result<an::consumer::ImageAsset> asset =
        an::consumer::ImageAsset::adopt(session, an::consumer::AnyImage{std::move(*image)});
    if (!asset.hasValue())
    {
        return std::nullopt;
    }
    an::Result<an::ui::ImageDocument> document =
        an::ui::ImageDocument::create(std::move(*asset), an::ui::DocumentNames{.displayName = name, .sourcePath = {}});
    if (!document.hasValue())
    {
        return std::nullopt;
    }
    return std::move(*document);
}

/// The metadata of an image a plate solve has solved, as a FITS header states it: a tangent plane of 0.01 degrees a
/// pixel about (120, 10), north up and east left, its reference at the centre of a 400 x 300 frame.
[[nodiscard]] an::ImageMetadata solvedMetadata()
{
    std::vector<an::CodecCard> cards;
    const auto add = [&cards](std::string keyword, std::string value) {
        an::Result<an::CodecCard> card =
            an::CodecCard::create(an::CodecNamespace::Fits, std::move(keyword), std::move(value), std::string{});
        EXPECT_TRUE(card.hasValue()) << card.status().message();
        if (card.hasValue())
        {
            cards.push_back(std::move(*card));
        }
    };
    add("CTYPE1", "'RA---TAN'");
    add("CTYPE2", "'DEC--TAN'");
    add("CUNIT1", "'deg'");
    add("CUNIT2", "'deg'");
    add("CRPIX1", "200.5");
    add("CRPIX2", "150.5");
    add("CRVAL1", "120.0");
    add("CRVAL2", "10.0");
    add("CD1_1", "-0.01");
    add("CD1_2", "0.0");
    add("CD2_1", "0.0");
    add("CD2_2", "0.01");
    add("RADESYS", "'ICRS'");
    an::Result<an::CodecMetadata> codec = an::CodecMetadata::create(an::SourceEncoding{}, std::move(cards));
    EXPECT_TRUE(codec.hasValue()) << codec.status().message();
    if (!codec.hasValue())
    {
        return an::ImageMetadata{};
    }
    return an::ImageMetadata::create(an::AcquisitionMetadata{}, an::ImageSemantics{}, an::AstrometricSolution{},
                                     an::Provenance{}, std::move(*codec), std::nullopt);
}

/// A view of the person's made from a document and made the active one; null when it cannot be.
ImageViewControl* openDocument(an::ui::shell::ApplicationCore& core, std::optional<an::ui::ImageDocument> document,
                               const std::string& name)
{
    EXPECT_TRUE(document.has_value());
    if (!document.has_value())
    {
        return nullptr;
    }
    ImageViewControl* const view =
        core.viewService().userViews().createNewImageViewControlFromImage(nullptr, std::move(*document), nullptr, name);
    EXPECT_NE(view, nullptr);
    if (view != nullptr)
    {
        core.viewService().setActiveImageViewControl(view);
        QCoreApplication::processEvents();
    }
    return view;
}

/// The first sample of the image a view shows, on its representation's scale: an integer sample is read as a fraction
/// of its largest value. NaN when the view shows nothing.
[[nodiscard]] double shownSample(const ImageViewControl& view)
{
    constexpr double kNothing = std::numeric_limits<double>::quiet_NaN();
    const std::shared_ptr<const an::consumer::ImageAsset> asset = view.document().asset();
    if (!asset)
    {
        return kNothing;
    }
    const std::optional<an::consumer::AssetReadLease> lease = an::tests::app::readOnTheGuiThread(*asset);
    if (!lease.has_value())
    {
        return kNothing;
    }
    return std::visit(
        []<typename SampleT>(const an::Image<SampleT>& typed) -> double {
            if (!typed.view().has_value())
            {
                return kNothing;
            }
            const auto row = typed.view()->row(0u, 0u);
            if (!row.has_value() || row->empty())
            {
                return kNothing;
            }
            const double sample = static_cast<double>((*row)[0]);
            if constexpr (std::is_integral_v<SampleT>)
            {
                return sample / static_cast<double>((std::numeric_limits<SampleT>::max)());
            }
            else
            {
                return sample;
            }
        },
        lease->image());
}

/// The picture a view's image widget paints now, taken once the widget has presented what it was asked to.
[[nodiscard]] QImage paintedPicture(const ImageViewControl& view)
{
    ImageViewWidget* const widget = view.getViewWidget();
    if (widget == nullptr)
    {
        return {};
    }
    (void)an::tests::app::processEventsUntil([widget]() { return widget->isPresentationIdle(); }, 5000);
    return widget->grab().toImage();
}

/// How many pixels two pictures of one size differ in.
[[nodiscard]] int differingPixels(const QImage& first, const QImage& second)
{
    if (first.size() != second.size())
    {
        return first.width() * first.height();
    }
    int differing = 0;
    for (int y = 0; y < first.height(); ++y)
    {
        for (int x = 0; x < first.width(); ++x)
        {
            differing += first.pixel(x, y) != second.pixel(x, y) ? 1 : 0;
        }
    }
    return differing;
}

/// The banner a view writes over its image, AUTOSTRETCH while it shows the image stretched; null when it has none.
[[nodiscard]] ViewControlTextOverlay* bannerOf(const ImageViewControl& view)
{
    ImageViewScrollArea* const area = view.getScrollArea();
    if (area == nullptr || area->viewport() == nullptr)
    {
        return nullptr;
    }
    for (QObject* const child : area->viewport()->children())
    {
        if (auto* const banner = dynamic_cast<ViewControlTextOverlay*>(child))
        {
            return banner;
        }
    }
    return nullptr;
}

/// Chooses an entry of the next menu that opens as a person does with the keys - the entry made active and Enter
/// pressed - and reads the menu's entries; a menu without the entry is closed.
[[nodiscard]] std::shared_ptr<ShownMenu> chooseInTheNextMenu(const QString& entry)
{
    auto shown = std::make_shared<ShownMenu>();
    (void)an::tests::app::answerWhenShown([shown, entry](QWidget* widget) {
        auto* const menu = qobject_cast<QMenu*>(widget);
        if (menu == nullptr || !menu->isVisible())
        {
            return false;
        }
        shown->seen = true;
        shown->at = menu->geometry().topLeft();
        shown->entries = entriesOf(*menu);
        for (QAction* const action : menu->actions())
        {
            if (action != nullptr && action->text() == entry)
            {
                menu->setActiveAction(action);
                QTest::keyClick(menu, Qt::Key_Return);
                return true;
            }
        }
        menu->close();
        return true;
    });
    return shown;
}

/// Presses the button of a tool bar's action named `text`, as a person clicks it; false when the button is disabled.
bool pressOn(QToolBar& bar, const QString& text)
{
    for (QAction* const action : bar.actions())
    {
        if (action != nullptr && action->text() == text)
        {
            QWidget* const button = bar.widgetForAction(action);
            EXPECT_NE(button, nullptr) << text.toStdString() << " has no button";
            if (button == nullptr || !button->isEnabled())
            {
                return false;
            }
            QTest::mouseClick(button, Qt::LeftButton);
            return true;
        }
    }
    ADD_FAILURE() << "the tool bar has no " << text.toStdString();
    return false;
}

// The active view's toolbar floats centred over the workspace, 12 px above its bottom, and follows a resize of the
// window.
TEST_F(WorkspacePage, TheToolbarFloatsOverTheDockAreaAndFollowsAResize)
{
    ImageViewControl* const view = openView(QStringLiteral("toolbar-floats"));
    ASSERT_NE(view, nullptr);
    settle();
    an::ui::observatory::WorkspacePage& page = *window().workspacePage();
    an::ui::AnFloatingToolbar* const toolbar = page.toolbar();
    ASSERT_TRUE(toolbar->isVisible());
    EXPECT_EQ(view->chromeMode(), an::ui::ViewChromeMode::External) << "the view still draws its own toolbar";
    const auto placedRight = [&]() {
        const QRect area = page.canvasArea();
        const QRect bar = toolbar->geometry();
        // The bar's body is 12 px above the area's edge; its 1 px edge line lies under the body.
        const int bodyBottom = bar.top() + toolbar->barHeight() - 1;
        return bar == toolbar->placementIn(area) && area.bottom() - bodyBottom == 12 &&
               std::abs(bar.center().x() - area.center().x()) <= 1;
    };
    const auto describe = [&]() {
        const QRect bar = toolbar->geometry();
        const QRect placed = toolbar->placementIn(page.canvasArea());
        const QRect area = page.canvasArea();
        return QStringLiteral("toolbar %1,%2 %3x%4; placed %5,%6 %7x%8; area %9,%10 %11x%12")
            .arg(bar.x())
            .arg(bar.y())
            .arg(bar.width())
            .arg(bar.height())
            .arg(placed.x())
            .arg(placed.y())
            .arg(placed.width())
            .arg(placed.height())
            .arg(area.x())
            .arg(area.y())
            .arg(area.width())
            .arg(area.height())
            .toStdString();
    };
    EXPECT_TRUE(placedRight()) << describe();

    const QSize before = window().size();
    window().resize(before.width() - 200, before.height() - 100);
    settle();
    EXPECT_TRUE(placedRight()) << "the toolbar did not follow the resize: " << describe();
    window().resize(before);
    settle();
    EXPECT_TRUE(placedRight());
}

/// Where a widget is in another's coordinates.
[[nodiscard]] QRect placeIn(const QWidget& widget, const QWidget& over)
{
    return QRect(over.mapFromGlobal(widget.mapToGlobal(QPoint(0, 0))), widget.size());
}

/// Whether a toolbar is 8 px above a sequence's player strip, covering none of it.
[[nodiscard]] bool clearOf(const an::ui::AnFloatingToolbar& toolbar, const QWidget& player)
{
    const QRect strip = placeIn(player, *toolbar.parentWidget());
    const QRect bar = toolbar.geometry();
    return !bar.intersects(strip) &&
           strip.top() - (bar.top() + toolbar.barHeight()) == an::ui::parts::kFloatingToolbarClearance;
}

/// Where a toolbar and a player strip are, for a failure's message.
[[nodiscard]] std::string describeOver(const an::ui::AnFloatingToolbar& toolbar, const QWidget& player)
{
    const QRect bar = toolbar.geometry();
    const QRect strip = placeIn(player, *toolbar.parentWidget());
    return QStringLiteral("toolbar %1,%2 %3x%4 (bar %5 high); player %6,%7 %8x%9, %10")
        .arg(bar.x())
        .arg(bar.y())
        .arg(bar.width())
        .arg(bar.height())
        .arg(toolbar.barHeight())
        .arg(strip.x())
        .arg(strip.y())
        .arg(strip.width())
        .arg(strip.height())
        .arg(player.isVisible() ? QStringLiteral("shown") : QStringLiteral("hidden"))
        .toStdString();
}

// A sequence keeps its player at the bottom of its view, under the toolbar centred at the bottom of the workspace: the
// toolbar is lifted until its bar is 8 px above the player, so it covers none of it - with the sequence the only view,
// split beside another and maximized - and is 12 px above the workspace's bottom again while the player is out of
// sight, behind another view's tab.
TEST_F(WorkspacePage, TheToolbarKeepsClearOfASequencesPlayer)
{
    ImageViewControl* const sequence = openSequence(QStringLiteral("toolbar-sequence"), 3u);
    ASSERT_NE(sequence, nullptr);
    ASSERT_TRUE(an::tests::app::processEventsUntil([sequence]() { return sequence->sequencePlayer() != nullptr; }));
    settle();
    an::ui::observatory::WorkspacePage& page = *window().workspacePage();
    an::ui::AnFloatingToolbar* const toolbar = page.toolbar();
    QWidget* const player = sequence->sequencePlayer()->widget();
    ASSERT_TRUE(toolbar->isVisible());
    ASSERT_TRUE(player->isVisible());
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return clearOf(*toolbar, *player); }, 3000))
        << "the only view: " << describeOver(*toolbar, *player);

    // Behind another view's tab the player is out of sight, and the toolbar is where it is over any image.
    ImageViewControl* const image = openView(QStringLiteral("toolbar-beside-sequence"));
    ASSERT_NE(image, nullptr);
    core().actions().action(an::ui::shell::ids::kGroupAllImages)->trigger();
    core().viewService().setActiveImageViewControl(image);
    settle();
    const auto atTheBottom = [&]() {
        const QRect area = page.canvasArea();
        return area.bottom() - (toolbar->geometry().top() + toolbar->barHeight() - 1) == 12;
    };
    ASSERT_TRUE(an::tests::app::processEventsUntil([player]() { return !player->isVisible(); }, 3000))
        << "grouped, the sequence is not behind the image's tab";
    EXPECT_TRUE(an::tests::app::processEventsUntil(atTheBottom, 3000))
        << "the player is out of sight: " << describeOver(*toolbar, *player);

    // Split beside the image, the player runs under one end of the toolbar.
    core().actions().action(an::ui::shell::ids::kSplitAllImages)->trigger();
    core().viewService().setActiveImageViewControl(sequence);
    settle();
    ASSERT_TRUE(an::tests::app::processEventsUntil([player]() { return player->isVisible(); }, 3000));
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return clearOf(*toolbar, *player); }, 3000))
        << "split: " << describeOver(*toolbar, *player);

    // Maximized, alone on the page.
    sequence->switchMaximized();
    settle();
    ASSERT_EQ(page.maximizedView(), sequence);
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return clearOf(*toolbar, *player); }, 3000))
        << "maximized: " << describeOver(*toolbar, *player);
    sequence->switchMaximized();
    settle();
}

// The toolbar shows the active view's own actions, and with two views it names the one it acts on.
TEST_F(WorkspacePage, TheToolbarActsOnTheActiveViewAndNamesItWithTwo)
{
    ImageViewControl* const first = openView(QStringLiteral("toolbar-first"));
    ASSERT_NE(first, nullptr);
    settle();
    an::ui::AnFloatingToolbar* const toolbar = window().workspacePage()->toolbar();
    EXPECT_EQ(toolbar->actions().zoomIn, first->chromeActions().zoomIn);
    EXPECT_FALSE(toolbar->shownParts().contains(QStringLiteral("name"))) << "one view is named";

    ImageViewControl* const second = openView(QStringLiteral("toolbar-second"));
    ASSERT_NE(second, nullptr);
    settle();
    EXPECT_EQ(toolbar->actions().zoomIn, second->chromeActions().zoomIn);
    EXPECT_TRUE(toolbar->shownParts().contains(QStringLiteral("name")));

    core().viewService().setActiveImageViewControl(first);
    settle();
    EXPECT_EQ(toolbar->actions().zoomIn, first->chromeActions().zoomIn);
}

// The history strip under the workspace shows the active view's history, and follows when another view is made the
// active one.
TEST_F(WorkspacePage, TheHistoryStripFollowsTheActiveView)
{
    ImageViewControl* const first = openView(QStringLiteral("strip-first"));
    ImageViewControl* const second = openView(QStringLiteral("strip-second"));
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    settle();
    an::ui::observatory::WorkspacePage& page = *window().workspacePage();
    EXPECT_TRUE(page.historyStrip()->isVisible());
    EXPECT_EQ(page.binder().historyView(), second);
    core().viewService().setActiveImageViewControl(first);
    settle();
    EXPECT_EQ(page.binder().historyView(), first);
    EXPECT_FALSE(page.historyStrip()->steps().steps.empty());
}

// The layout icons are 1.1's dock tool bar's: the lock's button, Group All Images, Split All Images, a separator
// and Fit Images To Window, the three the catalogue's own actions with their icons and tooltips; shown while the
// workspace is.
TEST_F(LayoutIcons, AreTheDockToolbarsFour)
{
    an::ui::observatory::WorkspaceToolbar* const icons = window().layoutIcons();
    ASSERT_NE(icons, nullptr);
    EXPECT_FALSE(icons->isVisible()) << "the layout icons show on Home";
    EXPECT_EQ(icons->lockButton()->toolTip(), QStringLiteral("Lock layout"));
    EXPECT_EQ(icons->groupButton()->defaultAction(), core().actions().action(an::ui::shell::ids::kGroupAllImages));
    EXPECT_EQ(icons->splitButton()->defaultAction(), core().actions().action(an::ui::shell::ids::kSplitAllImages));
    EXPECT_EQ(icons->fitButton()->defaultAction(), core().actions().action(an::ui::shell::ids::kFitImagesToWindow));
    EXPECT_EQ(icons->groupButton()->toolTip(), icons->groupButton()->defaultAction()->toolTip());

    // In 1.1's order, the separator before Fit.
    std::vector<QWidget*> order;
    for (QWidget* child : icons->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly))
    {
        order.push_back(child);
    }
    std::sort(order.begin(), order.end(), [](const QWidget* a, const QWidget* b) { return a->x() < b->x(); });
    ASSERT_EQ(order.size(), 5u);
    EXPECT_EQ(order[0], icons->lockButton());
    EXPECT_EQ(order[1], icons->groupButton());
    EXPECT_EQ(order[2], icons->splitButton());
    EXPECT_NE(qobject_cast<QFrame*>(order[3]), nullptr);
    EXPECT_EQ(order[4], icons->fitButton());

    ASSERT_NE(openView(QStringLiteral("layout-icons-shown")), nullptr);
    settle();
    EXPECT_TRUE(icons->isVisible());
}

// The lock's button locks the layout, which then refuses a drag, and its icon and tooltip turn to Unlock; a second
// click unlocks it.
TEST_F(LayoutIcons, TheLockTogglesItsIconAndRefusesDrags)
{
    ImageViewControl* const view = openView(QStringLiteral("layout-lock"));
    ASSERT_NE(view, nullptr);
    settle();
    an::ui::observatory::WorkspaceToolbar* const icons = window().layoutIcons();
    const an::ui::shell::DockDrag drag{.mainWindow = shell().viewHost().dockTarget(view).mainWindow,
                                       .dockWidget = view->getDockWidget()};
    ASSERT_TRUE(an::ui::shell::DockHooks::allowsDrag(drag));
    const QIcon lockIcon = icons->lockButton()->icon();

    QTest::mouseClick(icons->lockButton(), Qt::LeftButton);
    EXPECT_TRUE(core().dockLayout().isLocked(shell().viewHost().dockTarget()));
    EXPECT_FALSE(an::ui::shell::DockHooks::allowsDrag(drag));
    EXPECT_EQ(icons->lockButton()->toolTip(), QStringLiteral("Unlock layout"));
    EXPECT_NE(icons->lockButton()->icon().cacheKey(), lockIcon.cacheKey());

    QTest::mouseClick(icons->lockButton(), Qt::LeftButton);
    EXPECT_FALSE(core().dockLayout().isLocked(shell().viewHost().dockTarget()));
    EXPECT_TRUE(an::ui::shell::DockHooks::allowsDrag(drag));
    EXPECT_EQ(icons->lockButton()->toolTip(), QStringLiteral("Lock layout"));
}

// A right click on a view opens the view's menu where the pointer is, entry for entry the menu every shell shows: it
// opens where a menu of those entries asked to open at the pointer opens, which on the suites' small screen is the
// place the screen leaves for it.
TEST_F(WorkspacePage, ViewMenuOpensAtTheCursor)
{
    ImageViewControl* const view = openView(QStringLiteral("view-menu"));
    ASSERT_NE(view, nullptr);
    settle();
    const std::shared_ptr<ShownMenu> shown = readTheNextMenu();
    const QPoint at = view->rect().center();
    const QPoint global = view->mapToGlobal(at);
    QContextMenuEvent event(QContextMenuEvent::Mouse, at, global);
    QCoreApplication::sendEvent(view, &event);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&shown]() { return shown->seen; }, 3000));
    ASSERT_FALSE(shown->entries.isEmpty());
    EXPECT_TRUE(shown->entries.contains(QStringLiteral("Show in File Browser")))
        << shown->entries.join(QStringLiteral(", ")).toStdString();

    QMenu reference;
    an::ui::shell::ViewMenuBuilder(core()).buildViewMenu(
        reference, *view, [](std::string_view menuId) { return window().menuBarOnAlt().menu(menuId); });
    EXPECT_EQ(entriesOf(reference), shown->entries);
    reference.popup(global);
    QCoreApplication::processEvents();
    EXPECT_EQ(reference.geometry().topLeft(), shown->at) << "the menu did not open where the pointer was";
    reference.close();
}

// A right click on a view's tab opens the tab's menu, over that view: Close, Close All Others, Close Tab Group, Float,
// Duplicate, Rename, Save File and Show In File Browser.
TEST_F(WorkspacePage, TabMenu)
{
    ImageViewControl* const first = openView(QStringLiteral("tab-menu-first"));
    ImageViewControl* const second = openView(QStringLiteral("tab-menu-second"));
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    settle();
    AN_TabBar* const tabs = first->getTabBar();
    ASSERT_NE(tabs, nullptr);
    int index = -1;
    for (int tab = 0; tab < tabs->count(); ++tab)
    {
        if (tabs->tabBar()->dockWidgetAt(tab) == first->getDockWidget()->dockWidget())
        {
            index = tab;
        }
    }
    ASSERT_GE(index, 0);
    const std::shared_ptr<ShownMenu> shown = readTheNextMenu();
    const QPoint at = tabs->tabRect(index).center();
    QContextMenuEvent event(QContextMenuEvent::Mouse, at, tabs->mapToGlobal(at));
    QCoreApplication::sendEvent(tabs, &event);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&shown]() { return shown->seen; }, 3000));
    for (const QString& entry : {QStringLiteral("Close"), QStringLiteral("Close All Others"),
                                 QStringLiteral("Close Tab Group"), QStringLiteral("Show in File Browser")})
    {
        EXPECT_TRUE(shown->entries.contains(entry))
            << entry.toStdString() << " is not in " << shown->entries.join(QStringLiteral(", ")).toStdString();
    }
    EXPECT_EQ(core().viewService().getActiveImageViewControl(), first) << "the tab's menu is not over its view";
}

// F11 maximizes the view over the workspace's page: the tab strips are out of sight, the toolbar and the history strip
// stay; Esc restores it.
TEST_F(WorkspacePage, MaximizeAndRestore)
{
    ImageViewControl* const view = openView(QStringLiteral("maximize-restore"));
    ASSERT_NE(view, nullptr);
    settle();
    an::ui::observatory::WorkspacePage& page = *window().workspacePage();
    AN_TabBar* const tabs = view->getTabBar();
    // The keys a view takes for itself reach its canvas, which has the focus.
    ImageViewWidget* canvas = nullptr;
    for (QWidget* child : view->findChildren<QWidget*>())
    {
        if (auto* const widget = dynamic_cast<ImageViewWidget*>(child); widget != nullptr && canvas == nullptr)
        {
            canvas = widget;
        }
    }
    ASSERT_NE(canvas, nullptr);
    canvas->setFocus();
    QTest::keyClick(canvas, Qt::Key_F11);
    settle();
    ASSERT_TRUE(view->isMaximized());
    EXPECT_EQ(page.maximizedView(), view);
    EXPECT_TRUE(tabs == nullptr || !tabs->isVisible()) << "a tab strip shows over the maximized view";
    EXPECT_TRUE(page.toolbar()->isVisible());
    EXPECT_TRUE(page.historyStrip()->isVisible());

    QTest::keyClick(canvas, Qt::Key_Escape);
    settle();
    EXPECT_FALSE(view->isMaximized());
    EXPECT_EQ(page.maximizedView(), nullptr);
    EXPECT_TRUE(page.toolbar()->isVisible());
}

// After a maximize the lock offers what the layout is not - Lock while it is free, Unlock while it is locked - and
// withdraws both while the view is maximized.
TEST_F(WorkspacePage, TheLockIsOfferedAgainAfterAMaximize)
{
    ImageViewControl* const view = openView(QStringLiteral("lock-after-maximize"));
    ASSERT_NE(view, nullptr);
    settle();
    QAction* const lock = core().actions().action(an::ui::shell::ids::kLockLayout);
    QAction* const unlock = core().actions().action(an::ui::shell::ids::kUnlockLayout);
    ASSERT_NE(lock, nullptr);
    ASSERT_NE(unlock, nullptr);

    view->switchMaximized();
    settle();
    EXPECT_FALSE(lock->isEnabled());
    EXPECT_FALSE(unlock->isEnabled());
    view->switchMaximized();
    settle();
    EXPECT_TRUE(lock->isEnabled());
    EXPECT_FALSE(unlock->isEnabled());

    lock->trigger();
    settle();
    view->switchMaximized();
    settle();
    view->switchMaximized();
    settle();
    EXPECT_FALSE(lock->isEnabled());
    EXPECT_TRUE(unlock->isEnabled());
    unlock->trigger();
    settle();
}

// The only workspace with every image floating lists the floating images with Dock here, and an image docked from the
// list is back in the workspace's dock area, its tools the workspace's again.
TEST_F(FloatingImagesPage, ListsFloatingImagesAndDocksThem)
{
    ImageViewControl* const view = openView(QStringLiteral("floating-image"));
    ASSERT_NE(view, nullptr);
    settle();
    view->getDockWidget()->setFloating(true);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() {
        settle();
        return window().workspacePage()->isFloatingImagesShown();
    })) << "every image floats, and the workspace does not list them";
    an::ui::observatory::FloatingImagesPage* const list = window().workspacePage()->floatingImages();
    ASSERT_EQ(list->views().size(), 1u);
    EXPECT_EQ(list->rowName(view), QString::fromUtf8(view->getUniqueName()));
    EXPECT_NE(window().floatingViewChrome().toolbarOf(view), nullptr) << "the floating image has no toolbar of its own";

    QPushButton* const dockHere = list->dockHereButton(view);
    ASSERT_NE(dockHere, nullptr);
    dockHere->click();
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() {
        settle();
        return !view->isInFloatingWindow() && !window().workspacePage()->isFloatingImagesShown();
    }));
    EXPECT_EQ(an::ui::shell::DockHooks::mainWindowHolding(view->getDockWidget()), window().workspaces().mainWindow());
    EXPECT_EQ(window().floatingViewChrome().toolbarOf(view), nullptr);
}

// A floating image's row is made once, its picture with it: a refresh of the page - one follows every press on an
// image, which makes it the active one - lists the same rows, and an image that floats after it adds its own row and
// leaves the others as they were. Remade, every press grabbed a picture of every floating image again.
TEST_F(FloatingImagesPage, ARowIsMadeOnceForItsImage)
{
    ImageViewControl* const first = openView(QStringLiteral("floating-kept-first"));
    ImageViewControl* const second = openView(QStringLiteral("floating-kept-second"), 0.5f);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    settle();
    first->getDockWidget()->setFloating(true);
    second->getDockWidget()->setFloating(true);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() {
        settle();
        return window().workspacePage()->isFloatingImagesShown() &&
               window().workspacePage()->floatingImages()->views().size() == 2u;
    })) << "every image floats, and the workspace does not list them";
    an::ui::observatory::FloatingImagesPage* const list = window().workspacePage()->floatingImages();
    const QPointer<QPushButton> firstRow = list->dockHereButton(first);
    const QPointer<QPushButton> secondRow = list->dockHereButton(second);
    ASSERT_FALSE(firstRow.isNull());
    ASSERT_FALSE(secondRow.isNull());

    // A press on each image makes it the active one, and the page is refreshed each time.
    for (ImageViewControl* const pressed : {first, second, first})
    {
        core().viewService().setActiveImageViewControl(pressed);
        settle();
    }
    ASSERT_EQ(list->views().size(), 2u);
    EXPECT_EQ(list->dockHereButton(first), firstRow.data()) << "a refresh made the rows again";
    EXPECT_EQ(list->dockHereButton(second), secondRow.data());

    // A third image floats: its row is added, and the others stay.
    ImageViewControl* const third = openView(QStringLiteral("floating-kept-third"), 0.75f);
    ASSERT_NE(third, nullptr);
    settle();
    third->getDockWidget()->setFloating(true);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() {
        settle();
        return window().workspacePage()->isFloatingImagesShown() && list->views().size() == 3u;
    }));
    EXPECT_FALSE(firstRow.isNull()) << "the row of an image still listed went";
    EXPECT_EQ(list->dockHereButton(first), firstRow.data());
    EXPECT_EQ(list->dockHereButton(second), secondRow.data());
    EXPECT_NE(list->dockHereButton(third), nullptr);
    EXPECT_EQ(list->rowName(third), QString::fromUtf8(third->getUniqueName()));
    for (ImageViewControl* const view : {first, second, third})
    {
        core().viewService().removeViewControl(view, true);
    }
    settle();
}

// A sequence that floats in a window of its own keeps its player at the bottom of the window, where the window's small
// toolbar floats: the toolbar is lifted until its bar is 8 px above the player.
TEST_F(FloatingImagesPage, TheFloatingToolbarKeepsClearOfTheSequencesPlayer)
{
    ImageViewControl* const sequence = openSequence(QStringLiteral("floating-sequence"), 3u);
    ASSERT_NE(sequence, nullptr);
    ASSERT_TRUE(an::tests::app::processEventsUntil([sequence]() { return sequence->sequencePlayer() != nullptr; }));
    settle();
    sequence->getDockWidget()->setFloating(true);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() {
        settle();
        return window().floatingViewChrome().toolbarOf(sequence) != nullptr;
    })) << "the floating sequence has no toolbar of its own";
    an::ui::AnFloatingToolbar* const toolbar = window().floatingViewChrome().toolbarOf(sequence);
    QWidget* const player = sequence->sequencePlayer()->widget();
    ASSERT_TRUE(an::tests::app::processEventsUntil([player]() { return player->isVisible(); }, 3000));
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return clearOf(*toolbar, *player); }, 3000))
        << describeOver(*toolbar, *player);
}

// A file dropped on the window opens in a view of the workspace.
TEST_F(WorkspacePage, DroppedFilesOpen)
{
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("observatory-dropped.fits"));
    std::optional<an::consumer::ImageAsset> asset = an::tests::app::filledAsset(session(), 0.5f);
    ASSERT_TRUE(asset.has_value());
    const an::Result<an::OutputIntent> intent =
        an::ui::appContext()->getOutputIntentProvider()->buildOutputIntent(*asset->descriptor(), an::CodecFormat::Fits);
    ASSERT_TRUE(intent.hasValue()) << intent.status().message();
    ASSERT_TRUE(an::ui::writeViewImage(session(), *asset, path, *intent, {}).ok());

    QMimeData data;
    data.setUrls({QUrl::fromLocalFile(path)});
    QDragEnterEvent enter(QPoint(200, 200), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    enter.ignore();
    QCoreApplication::sendEvent(&window(), &enter);
    ASSERT_TRUE(enter.isAccepted()) << "the window refuses a file dragged over it";
    QDropEvent drop(QPointF(200, 200), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    drop.ignore();
    QCoreApplication::sendEvent(&window(), &drop);
    EXPECT_TRUE(drop.isAccepted());
    EXPECT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            for (ImageViewControl* view : views())
            {
                if (view->hasImage() && QDir::cleanPath(view->document().names().sourcePath) == QDir::cleanPath(path))
                {
                    return window().isWorkspaceShown();
                }
            }
            return false;
        },
        20000));
    QFile::remove(path);
}

// The toolbar over the workspace carries the active view's own tools: Fit, Zoom Out, Zoom In, Zoom 100 %, Maximize,
// the channel, the display mode and its Autostretch Settings, the statistics overlay, Show Astrometry and More.
TEST_F(WorkspacePage, TheToolbarCarriesTheViewsTools)
{
    ImageViewControl* const view = openView(QStringLiteral("toolbar-tools"));
    ASSERT_NE(view, nullptr);
    settle();
    an::ui::AnFloatingToolbar* const toolbar = window().workspacePage()->toolbar();
    const an::ui::ViewChromeActions& actions = view->chromeActions();
    // The tools every image has; the others are offered as the image allows, and are on the toolbar when they are.
    for (const QAction* action : {actions.fit, actions.zoomOut, actions.zoomIn, actions.zoom100, actions.maximize})
    {
        ASSERT_NE(action, nullptr);
        EXPECT_NE(toolbar->buttonFor(action), nullptr) << action->text().toStdString() << " is not on the toolbar";
    }
    for (const QAction* action : {actions.autostretchSettings, actions.statisticsOverlay, actions.showAstrometry})
    {
        if (action != nullptr)
        {
            EXPECT_NE(toolbar->buttonFor(action), nullptr) << action->text().toStdString() << " is not on the toolbar";
        }
    }
    EXPECT_NE(toolbar->channelField(), nullptr);
    EXPECT_NE(toolbar->displayModeSegments(), nullptr);
    EXPECT_NE(toolbar->moreButton(), nullptr);
}

// Zoom In on the toolbar enlarges the active view, as the view's own button did.
TEST_F(WorkspacePage, TheToolbarZoomsTheActiveView)
{
    ImageViewControl* const view = openView(QStringLiteral("toolbar-zoom"));
    ASSERT_NE(view, nullptr);
    settle();
    view->zoom100();
    settle();
    const float before = view->getCurrentZoom();
    QAbstractButton* const zoomIn = window().workspacePage()->toolbar()->buttonFor(view->chromeActions().zoomIn);
    ASSERT_NE(zoomIn, nullptr);
    zoomIn->click();
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return view->getCurrentZoom() > before; }, 3000));
}

// The display mode's segments on the toolbar switch the active view between Linear and Autostretch.
TEST_F(WorkspacePage, TheToolbarSwitchesTheDisplayMode)
{
    ImageViewControl* const view = openView(QStringLiteral("toolbar-display-mode"));
    ASSERT_NE(view, nullptr);
    settle();
    an::ui::AnFloatingToolbar* const toolbar = window().workspacePage()->toolbar();
    QComboBox* const mode = view->chromeActions().displayMode;
    ASSERT_NE(mode, nullptr);
    const int before = mode->currentIndex();
    QAbstractButton* const other = toolbar->displayModeSegment(before == 0 ? 1 : 0);
    ASSERT_NE(other, nullptr);
    other->click();
    settle();
    EXPECT_NE(mode->currentIndex(), before) << "the toolbar's segment did not change the view's display mode";
}

// The channel field on the toolbar lists the active colour view's channels and shows the one chosen: Red chosen as a
// person chooses it, the view shows the red channel alone, in grey, and the field names it.
TEST_F(WorkspacePage, TheToolbarsChannelFieldShowsTheChannelChosen)
{
    ImageViewControl* const view =
        openDocument(core(),
                     paintedDocument(session(), QStringLiteral("toolbar-channel"), 32u, 24u, true,
                                     [](std::uint32_t, std::uint32_t, const std::uint32_t channel) {
                                         return channel == 0u ? 0.8f : (channel == 1u ? 0.4f : 0.2f);
                                     }),
                     "toolbar-channel");
    ASSERT_NE(view, nullptr);
    settle();
    an::ui::AnFloatingToolbar* const toolbar = window().workspacePage()->toolbar();
    // Shown as it is, without a stretch, so the colours painted are the samples'.
    QComboBox* const mode = view->chromeActions().displayMode;
    ASSERT_NE(mode, nullptr);
    QAbstractButton* const linear = toolbar->displayModeSegment(mode->findText(QStringLiteral("Linear")));
    ASSERT_NE(linear, nullptr);
    linear->click();
    settle();
    const auto centre = [view]() {
        const QImage picture = paintedPicture(*view);
        return picture.isNull() ? QColor() : picture.pixelColor(picture.width() / 2, picture.height() / 2);
    };
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            const QColor shown = centre();
            return shown.isValid() && shown.red() > shown.blue() + 60;
        },
        5000))
        << "the colour image is not painted in colour";

    QAbstractButton* const field = toolbar->channelField();
    ASSERT_NE(field, nullptr);
    ASSERT_TRUE(field->isEnabled());
    const std::shared_ptr<ShownMenu> menu = chooseInTheNextMenu(QStringLiteral("Red"));
    field->click();
    settle();
    ASSERT_TRUE(menu->seen) << "the field listed no channels";
    for (const QString& channel : {QStringLiteral("Red"), QStringLiteral("Green"), QStringLiteral("Blue")})
    {
        EXPECT_TRUE(menu->entries.contains(channel)) << menu->entries.join(QStringLiteral(", ")).toStdString();
    }
    EXPECT_EQ(view->displayedComposition(), ImageCompositionMode::r_mode) << "the view does not show the red channel";
    EXPECT_EQ(field->text(), QStringLiteral("Red")) << "the field does not name the channel shown";
    EXPECT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            const QColor shown = centre();
            return shown.isValid() && std::abs(shown.red() - shown.green()) <= 2 &&
                   std::abs(shown.green() - shown.blue()) <= 2 && shown.red() > 120;
        },
        5000))
        << "the red channel is not painted alone, in grey";
}

// The AUTOSTRETCH banner is written over an image the view shows stretched, and only then: switched on the toolbar,
// it comes with Autostretch, in its tone, and goes with Linear.
TEST_F(WorkspacePage, TheAutostretchBannerFollowsTheDisplayModeChosenOnTheToolbar)
{
    ImageViewControl* const view = openView(QStringLiteral("toolbar-banner"));
    ASSERT_NE(view, nullptr);
    settle();
    an::ui::AnFloatingToolbar* const toolbar = window().workspacePage()->toolbar();
    QComboBox* const mode = view->chromeActions().displayMode;
    ASSERT_NE(mode, nullptr);
    QAbstractButton* const stretched = toolbar->displayModeSegment(mode->findText(QStringLiteral("Autostretch")));
    QAbstractButton* const linear = toolbar->displayModeSegment(mode->findText(QStringLiteral("Linear")));
    ASSERT_NE(stretched, nullptr);
    ASSERT_NE(linear, nullptr);

    linear->click();
    settle();
    ViewControlTextOverlay* const banner = bannerOf(*view);
    ASSERT_NE(banner, nullptr) << "the view has no banner";
    EXPECT_FALSE(banner->isVisible()) << "the banner is written over an image shown as it is";

    stretched->click();
    settle();
    EXPECT_TRUE(banner->isVisible()) << "no banner over the stretched image";
    EXPECT_EQ(banner->textColour(), an::ui::imageViewOverlayAutostretchColor(an::ui::isDarkTheme()));

    linear->click();
    settle();
    EXPECT_FALSE(banner->isVisible()) << "the banner stayed when the image went back to Linear";
}

// Show Astrometry is on the toolbar of a solved image and not on one without a solution; pressed, the view draws the
// sky's grid over the image, and pressed again takes it away.
TEST_F(WorkspacePage, ShowAstrometryOnTheToolbarDrawsTheGridOverASolvedImage)
{
    ImageViewControl* const unsolved = openView(QStringLiteral("toolbar-unsolved"));
    ASSERT_NE(unsolved, nullptr);
    settle();
    an::ui::AnFloatingToolbar* const toolbar = window().workspacePage()->toolbar();
    ASSERT_NE(unsolved->chromeActions().showAstrometry, nullptr);
    const QAbstractButton* const absent = toolbar->buttonFor(unsolved->chromeActions().showAstrometry);
    EXPECT_TRUE(absent == nullptr || !absent->isVisible()) << "Show Astrometry is offered over an unsolved image";

    ImageViewControl* const solved =
        openDocument(core(),
                     paintedDocument(
                         session(), QStringLiteral("toolbar-solved"), 400u, 300u, false,
                         [](std::uint32_t, std::uint32_t, std::uint32_t) { return 0.2f; }, solvedMetadata()),
                     "toolbar-solved");
    ASSERT_NE(solved, nullptr);
    settle();
    ASSERT_TRUE(solved->imageSolution().has_value()) << "the image's header states no solution";
    QAction* const show = solved->chromeActions().showAstrometry;
    ASSERT_NE(show, nullptr);
    QAbstractButton* button = nullptr;
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            button = toolbar->buttonFor(show);
            return button != nullptr && button->isVisible() && button->isEnabled();
        },
        5000))
        << "Show Astrometry is not on the solved image's toolbar";
    ASSERT_FALSE(show->isChecked());
    const QImage bare = paintedPicture(*solved);
    ASSERT_FALSE(bare.isNull());

    button->click();
    settle();
    EXPECT_TRUE(show->isChecked());
    EXPECT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            solved->getViewWidget()->update();
            return differingPixels(bare, paintedPicture(*solved)) > 100;
        },
        5000))
        << "no grid is drawn over the solved image";

    button->click();
    settle();
    EXPECT_FALSE(show->isChecked());
    EXPECT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            solved->getViewWidget()->update();
            return differingPixels(bare, paintedPicture(*solved)) == 0;
        },
        5000))
        << "the grid stayed over the image";
}

// The player under a sequence steps and plays its frames as a person presses its buttons: Next and Previous show the
// frame after and the frame before, Next stops at the last, and Play from the first moves through the frames to the
// last, where it stops.
TEST_F(WorkspacePage, TheSequencePlayerStepsAndPlaysTheFramesAsItsButtonsArePressed)
{
    ImageViewControl* const sequence = openSequence(QStringLiteral("player-steps"), 3u);
    ASSERT_NE(sequence, nullptr);
    ASSERT_TRUE(an::tests::app::processEventsUntil([sequence]() { return sequence->sequencePlayer() != nullptr; }));
    settle();
    an::ui::IViewSequencePlayer* const player = sequence->sequencePlayer();
    auto* const bar = qobject_cast<QToolBar*>(player->widget());
    ASSERT_NE(bar, nullptr);
    ASSERT_TRUE(an::tests::app::processEventsUntil([bar]() { return bar->isVisible(); }, 3000));
    const auto showing = [sequence](const std::uint64_t frame) {
        const std::optional<an::ui::DocumentSequence> state = sequence->document().sequence();
        return state.has_value() && state->currentFrame == frame &&
               std::abs(shownSample(*sequence) - (0.1 + 0.1 * static_cast<double>(frame))) < 0.01;
    };
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() { return showing(0u); }, 5000))
        << "the sequence does not open on its first frame";

    ASSERT_TRUE(pressOn(*bar, QStringLiteral("Next frame")));
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return showing(1u); }, 5000))
        << "Next did not show the second frame";
    ASSERT_TRUE(pressOn(*bar, QStringLiteral("Next frame")));
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return showing(2u); }, 5000))
        << "Next did not show the last frame";
    (void)pressOn(*bar, QStringLiteral("Next frame"));
    settle();
    EXPECT_TRUE(showing(2u)) << "Next went past the last frame";
    ASSERT_TRUE(pressOn(*bar, QStringLiteral("Previous frame")));
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return showing(1u); }, 5000))
        << "Previous did not show the frame before";
    ASSERT_TRUE(pressOn(*bar, QStringLiteral("Previous frame")));
    ASSERT_TRUE(an::tests::app::processEventsUntil([&]() { return showing(0u); }, 5000));

    ASSERT_TRUE(pressOn(*bar, QStringLiteral("Play sequence")));
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return !player->isPlaying() && showing(2u); }, 10000))
        << "Play did not move through the frames to the last and stop there";
}

// Save as writes the active view to the file the person chooses.
TEST_F(WorkspacePage, SaveAsWritesTheActiveView)
{
    ImageViewControl* const view = openView(QStringLiteral("save-as"), 0.625f);
    ASSERT_NE(view, nullptr);
    settle();
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("observatory-saved-as.fits"));
    QFile::remove(path);
    an::tests::app::Answered dialog;
    an::tests::app::chooseInTheNextFileDialog({path}, &dialog);
    QAction* const saveAs = core().actions().action(an::ui::shell::ids::kSaveAs);
    ASSERT_NE(saveAs, nullptr);
    saveAs->trigger();
    EXPECT_TRUE(dialog.seen);
    EXPECT_FALSE(dialog.refused) << dialog.refusal.toStdString();
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return QFileInfo::exists(path); }, 20000));
    QFile::remove(path);
}

// Save As writes the active one of two views, in the format the name it is given says, and the view is the file's from
// then on: its FITS is read back, opened again as a person opens it, with the active view's samples; its TIFF begins as
// a TIFF does. The other view is left as it was.
TEST_F(WorkspacePage, SaveAsWritesTheActiveViewInTheFormatItsNameSays)
{
    ImageViewControl* const other = openView(QStringLiteral("save-as-other"), 0.25f);
    ImageViewControl* const view = openView(QStringLiteral("save-as-active"), 0.625f);
    ASSERT_NE(other, nullptr);
    ASSERT_NE(view, nullptr);
    settle();
    core().viewService().setActiveImageViewControl(view);
    QAction* const saveAs = core().actions().action(an::ui::shell::ids::kSaveAs);
    ASSERT_NE(saveAs, nullptr);
    const auto saveTo = [saveAs](const QString& path) {
        QFile::remove(path);
        an::tests::app::Answered dialog;
        an::tests::app::chooseInTheNextFileDialog({path}, &dialog);
        saveAs->trigger();
        EXPECT_TRUE(dialog.seen);
        EXPECT_FALSE(dialog.refused) << dialog.refusal.toStdString();
        return an::tests::app::processEventsUntil([&]() { return QFileInfo(path).size() > 0; }, 20000);
    };

    const QString tiff = QDir(QDir::tempPath()).filePath(QStringLiteral("observatory-saved-as.tif"));
    ASSERT_TRUE(saveTo(tiff)) << "no TIFF was written";
    QFile written(tiff);
    ASSERT_TRUE(written.open(QIODevice::ReadOnly));
    const QByteArray magic = written.read(4);
    written.close();
    EXPECT_TRUE(magic == QByteArray("II*\0", 4) || magic == QByteArray("MM\0*", 4)) << "the file is no TIFF";

    const QString fits = QDir(QDir::tempPath()).filePath(QStringLiteral("observatory-saved-as.fits"));
    ASSERT_TRUE(saveTo(fits)) << "no FITS was written";
    // The view takes the file's name once the save has landed on the GUI thread.
    EXPECT_TRUE(an::tests::app::processEventsUntil([view]() {
        return QFileInfo(QString::fromStdString(view->getFileName())).fileName() ==
               QStringLiteral("observatory-saved-as.fits");
    })) << "the view is not the file's: "
        << view->getFileName();
    EXPECT_TRUE(other->getFileName().empty() || QFileInfo(QString::fromStdString(other->getFileName())).fileName() !=
                                                    QStringLiteral("observatory-saved-as.fits"))
        << "the other view was saved";
    QFile header(fits);
    ASSERT_TRUE(header.open(QIODevice::ReadOnly));
    EXPECT_TRUE(header.read(9) == QByteArray("SIMPLE  =")) << "the file is no FITS";
    header.close();

    // Read back: the saved view closed, and the file opened again.
    const QPointer<ImageViewControl> saved(view);
    core().viewService().removeViewControl(view, true);
    ASSERT_TRUE(an::tests::app::processEventsUntil([&saved]() {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return saved.isNull();
    }));
    const std::size_t before = core().viewService().getListOfViewControls().size();
    an::tests::app::Answered opened;
    an::tests::app::chooseInTheNextFileDialog({fits}, &opened);
    QAction* const open = core().actions().action(an::ui::shell::ids::kOpen);
    ASSERT_NE(open, nullptr);
    open->trigger();
    ImageViewControl* reopened = nullptr;
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [&]() {
            for (ImageViewControl* const candidate : core().viewService().getListOfViewControls())
            {
                if (candidate != nullptr && candidate->hasImage() &&
                    QFileInfo(QString::fromStdString(candidate->getFileName())).fileName() ==
                        QStringLiteral("observatory-saved-as.fits"))
                {
                    reopened = candidate;
                }
            }
            return reopened != nullptr && core().viewService().getListOfViewControls().size() > before - 1u;
        },
        20000))
        << "the saved file did not open again";
    EXPECT_NEAR(an::tests::app::viewSample(*reopened), 0.625, 1e-3) << "the file holds another image";
    QFile::remove(tiff);
    QFile::remove(fits);
}

// Close All Others closes every image but the active one, and Close All closes every image, each asked about as Close
// asks: triggered as a person triggers them from the menu or the palette.
TEST_F(WorkspacePage, CloseAllOthersAndCloseAllCloseWhatTheyName)
{
    const QPointer<ImageViewControl> first(openView(QStringLiteral("close-first")));
    const QPointer<ImageViewControl> kept(openView(QStringLiteral("close-kept")));
    const QPointer<ImageViewControl> third(openView(QStringLiteral("close-third")));
    ASSERT_FALSE(first.isNull());
    ASSERT_FALSE(kept.isNull());
    ASSERT_FALSE(third.isNull());
    settle();
    core().viewService().setActiveImageViewControl(kept.data());
    auto answered = std::make_shared<an::tests::app::Answered>();
    const std::shared_ptr<an::tests::app::WindowPoll> answering = an::tests::app::answerWhenShown(
        [answered](QWidget* box) { return an::tests::app::pressYesOrOk(box, answered.get()); }, true);
    const auto gone = [](const QPointer<ImageViewControl>& view) {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return view.isNull();
    };

    QAction* const others = core().actions().action(an::ui::shell::ids::kCloseAllOthers);
    ASSERT_NE(others, nullptr);
    ASSERT_TRUE(others->isEnabled());
    others->trigger();
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return gone(first) && gone(third); }))
        << "Close All Others left another image open";
    EXPECT_FALSE(kept.isNull()) << "Close All Others closed the active image";

    const QPointer<ImageViewControl> fourth(openView(QStringLiteral("close-fourth")));
    ASSERT_FALSE(fourth.isNull());
    settle();
    QAction* const all = core().actions().action(an::ui::shell::ids::kCloseAll);
    ASSERT_NE(all, nullptr);
    ASSERT_TRUE(all->isEnabled());
    all->trigger();
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() { return gone(kept) && gone(fourth); }))
        << "Close All left an image open";
    EXPECT_TRUE(core().viewService().getListOfViewControls().empty());
    answering->ended = true;
}

/// The admissions the session has made and refused since it opened.
[[nodiscard]] std::uint64_t admissionsSoFar(const an::consumer::EngineSession& engine)
{
    const an::consumer::AdmissionSnapshot admission = engine.admission();
    return admission.admitted + admission.refusedBusy;
}

/// Waits until the work the open views started has ended: longer than the readout gathers changes for, the pool
/// drained after it, twice.
void drain()
{
    for (int round = 0; round < 2; ++round)
    {
        QElapsedTimer waited;
        waited.start();
        while (waited.elapsed() < 2 * an::ui::shell::ReadoutController::kDebounce.count() + 100)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        }
        QThreadPool::globalInstance()->waitForDone();
        settle();
    }
}

// Changing place - Home, the workspace, Home again - with four images open asks the engine for nothing: the pages are
// kept alive, and nothing is measured again.
TEST_F(ChangingPlace, CausesNoEngineAdmission)
{
    for (int index = 0; index < 4; ++index)
    {
        ASSERT_NE(openView(QStringLiteral("changing-place-%1").arg(index)), nullptr);
    }
    drain();
    const std::uint64_t before = admissionsSoFar(session());
    for (int round = 0; round < 3; ++round)
    {
        window().showHome();
        settle();
        window().showViews();
        settle();
    }
    drain();
    EXPECT_EQ(admissionsSoFar(session()), before) << "changing place asked the engine";
}

/// Sees whether a widget has painted since it was last asked.
class Painted final : public QObject
{
public:
    bool painted = false;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event != nullptr && event->type() == QEvent::Paint)
        {
            painted = true;
        }
        return QObject::eventFilter(watched, event);
    }
};

// The time from a click on the rail to the painted page, with four 60-megapixel images open, the workspace and Home in
// turn, the median of twenty changes. Measured, never asserted, and only when AFTERNIGHT_TEST_TIMINGS=1 asks for it.
TEST_F(Timing, ChangingPlace)
{
    if (qEnvironmentVariable("AFTERNIGHT_TEST_TIMINGS") != QStringLiteral("1"))
    {
        GTEST_SKIP() << "a time is measured only when AFTERNIGHT_TEST_TIMINGS=1 asks for it";
    }
    for (int index = 0; index < 4; ++index)
    {
        std::optional<an::consumer::ImageAsset> asset = an::tests::app::filledAsset(session(), 0.25f, 7746u, 7746u);
        ASSERT_TRUE(asset.has_value());
        an::Result<an::ui::ImageDocument> document = an::ui::ImageDocument::create(
            std::move(*asset), an::ui::DocumentNames{.displayName = QStringLiteral("large-%1").arg(index)});
        ASSERT_TRUE(document.hasValue());
        ASSERT_NE(core().viewService().userViews().createNewImageViewControlFromImage(nullptr, std::move(*document),
                                                                                      nullptr, "large"),
                  nullptr);
    }
    drain();
    an::ui::AnIconRail& rail = *window().rail();
    Painted home;
    Painted workspace;
    window().homePage()->installEventFilter(&home);
    window().workspacePage()->installEventFilter(&workspace);
    std::vector<double> times;
    for (int change = 0; change < 20; ++change)
    {
        const bool toHome = change % 2 == 0;
        Painted& target = toHome ? home : workspace;
        target.painted = false;
        const QRect item =
            rail.itemRect(QString::fromLatin1(toHome ? an::ui::observatory::ObservatoryWindow::kRailHome
                                                     : an::ui::observatory::ObservatoryWindow::kRailWorkspace));
        QElapsedTimer timer;
        timer.start();
        QTest::mouseClick(&rail, Qt::LeftButton, Qt::NoModifier, item.center());
        while (!target.painted && timer.elapsed() < 5000)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 1);
        }
        times.push_back(static_cast<double>(timer.nsecsElapsed()) / 1.0e6);
    }
    window().homePage()->removeEventFilter(&home);
    window().workspacePage()->removeEventFilter(&workspace);
    std::sort(times.begin(), times.end());
    const double median = times[times.size() / 2];
    std::printf("\nChanging place with four 60-megapixel images open, median of 20 changes: %.2f ms (max %.2f ms)\n",
                median, times.back());
    ::testing::Test::RecordProperty("medianMs", std::to_string(median));
}

} // namespace
} // namespace an::tests::observatory
