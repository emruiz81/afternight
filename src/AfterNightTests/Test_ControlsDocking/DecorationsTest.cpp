// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// The decorations, made through the application's view factory: a floating window that holds one task shows the
// task and nothing else of the dock library's - no tab strip, no second title bar - and the window that shows the
// drop indicators, with the band that marks where a dock widget would land, can be a class of the product's own.

#include "DockingTestSupport.h"

#include "controls/DockDropIndicators.h"
#include "controls/KDDockWidgetsHelper.h"
#include "theme/AnDesignTokens.h"
#include "theme/AnProxyStyle.h"
#include "theme/KddwProxyStyle.h"
#include "theme/ObservatoryDock.h"

#include <QAbstractButton>
#include <QStackedWidget>
#include <QTabBar>
#include <QApplication>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

namespace an::tests::docking
{

namespace
{

template <typename T> int visibleCount(const QWidget* window)
{
    int count = 0;
    const auto found = window->findChildren<T*>();
    for (const auto* widget : found)
    {
        if (widget->isVisible())
        {
            ++count;
        }
    }
    return count;
}

} // namespace

class Decorations : public DockingTest
{
};

TEST_F(Decorations, AFloatingViewShowsItsTabStrip)
{
    auto* view = makeView(QStringLiteral("view"));
    floatAt(view, QRect(520, 40, 300, 240));

    auto* window = windowOf(view);
    EXPECT_NE(dynamic_cast<AN_FloatingWindow*>(window), nullptr) << "the window is the application's decoration";
    EXPECT_EQ(visibleCount<AN_TabBar>(window), 1);
    EXPECT_EQ(visibleCount<AN_TitleBar>(window), 0) << "a floating image window is headed by its tab strip";
    EXPECT_GT(placeIn(view, window).y(), 12) << "the strip stands above the image";
}

TEST_F(Decorations, ATaskWindowShowsNoTabStripAndNoSecondTitleBar)
{
    auto* task = makeTask(QStringLiteral("task"));
    showAsTaskWindow(task, QRect(520, 40, 300, 240));

    auto* window = windowOf(task);
    ASSERT_TRUE(task->isFloating());
    EXPECT_NE(dynamic_cast<AN_FloatingWindow*>(window), nullptr) << "the window is the application's decoration";
    EXPECT_EQ(visibleCount<AN_TabBar>(window), 0);

    if (floatingWindowsUseTheNativeTitleBar())
    {
        EXPECT_EQ(visibleCount<AN_TitleBar>(window), 0) << "the system's title bar is the only one";
        EXPECT_LE(placeIn(task, window).y(), 8) << "the task starts at the top of the window";
    }
    else
    {
        EXPECT_EQ(visibleCount<AN_TitleBar>(window), 1) << "the application's title bar is the only one";
        const auto titleBars = window->findChildren<AN_TitleBar*>();
        int below = 0;
        for (const auto* titleBar : titleBars)
        {
            if (titleBar->isVisible())
            {
                below = placeIn(titleBar, window).y() + titleBar->height();
            }
        }
        EXPECT_LE(placeIn(task, window).y(), below + 8) << "the task starts under the title bar";
    }

    EXPECT_GE(task->height(), window->height() - 48) << "the task has the window's height, less one title bar at most";
}

// Tab goes round a floating window headed by the library's title bar - the one a window has where the system's is not
// used, on X11 every floating window - and never stops at the bar. The library hands a focused title bar's focus to
// the control last used under it: a bar Tab reached gave it back to the control Tab had just left, and Tab could not
// leave the window's last control. A click on the bar still focuses that control. Where the system's title bar heads
// the window - on Windows - the library's is not shown, and Tab goes round the window's own controls.
TEST_F(Decorations, TabGoesRoundAWindowHeadedByTheLibrarysTitleBar)
{
    auto* task = makeTask(QStringLiteral("task"));
    auto* guest = new QWidget;
    auto* layout = new QVBoxLayout(guest);
    auto* first = new QLineEdit(guest);
    auto* last = new QLineEdit(guest);
    layout->addWidget(first);
    layout->addWidget(last);
    // The library gives back the guest it replaces, and deletes none.
    std::unique_ptr<QWidget> placeholder(task->widget());
    task->setWidget(guest);
    task->dockWidget()->setFloatingWindowFlags(KDDockWidgets::FloatingWindowFlag::AlwaysTitleBarWhenFloating);
    floatAt(task, QRect(520, 40, 300, 240));

    QWidget* const window = windowOf(task);
    ASSERT_NE(window, nullptr);
    const auto titleBars = window->findChildren<AN_TitleBar*>();
    const auto shown =
        std::find_if(titleBars.cbegin(), titleBars.cend(), [](const AN_TitleBar* bar) { return bar->isVisible(); });
    if (floatingWindowsUseTheNativeTitleBar())
    {
        // Compared, not printed: a list's iterator converts to a pointer only through a conversion Qt deprecates.
        EXPECT_TRUE(shown == titleBars.cend()) << "the system's title bar is the only one";
    }
    else
    {
        ASSERT_TRUE(shown != titleBars.cend()) << "the window is headed by the library's title bar";
        EXPECT_NE((*shown)->focusPolicy() & Qt::ClickFocus, 0) << "a click on the bar focuses the control last used";
        EXPECT_EQ((*shown)->focusPolicy() & Qt::TabFocus, 0) << "the bar is a stop of Tab";
    }

    // A window manager grants the activation when it answers; the suites' platform at once.
    window->activateWindow();
    QElapsedTimer waited;
    waited.start();
    while (!window->isActiveWindow() && waited.elapsed() < 5000)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    ASSERT_TRUE(window->isActiveWindow());
    first->setFocus(Qt::TabFocusReason);
    settle();
    ASSERT_EQ(QApplication::focusWidget(), first);

    const auto pressTab = [] {
        QWidget* const focused = QApplication::focusWidget();
        QKeyEvent press(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(focused, &press);
        QKeyEvent release(QEvent::KeyRelease, Qt::Key_Tab, Qt::NoModifier);
        QCoreApplication::sendEvent(focused, &release);
        settle();
    };
    pressTab();
    ASSERT_EQ(QApplication::focusWidget(), last);
    // From the last control Tab goes on - to the bar's buttons, where every control takes Tab - and comes back.
    constexpr int kMostPresses = 8;
    int presses = 0;
    for (; presses < kMostPresses && QApplication::focusWidget() != first; ++presses)
    {
        QWidget* const before = QApplication::focusWidget();
        pressTab();
        ASSERT_NE(QApplication::focusWidget(), before)
            << "Tab stays in " << (before != nullptr ? before->metaObject()->className() : "nothing");
        ASSERT_NE(QApplication::focusWidget(), nullptr) << "Tab left the window";
        ASSERT_EQ(QApplication::focusWidget()->window(), window) << "Tab left the window";
    }
    EXPECT_EQ(QApplication::focusWidget(), first) << "Tab did not come back in " << kMostPresses << " presses";
}

TEST_F(Decorations, ATaskWindowKeepsItsDecorationsBesideAViewsWindow)
{
    auto* view = makeView(QStringLiteral("view"));
    auto* task = makeTask(QStringLiteral("task"));
    floatAt(view, QRect(40, 40, 300, 240));
    showAsTaskWindow(task, QRect(420, 40, 300, 240));

    EXPECT_EQ(visibleCount<AN_TabBar>(windowOf(view)), 1) << "what a task's window hides, a view's window still shows";
    EXPECT_EQ(visibleCount<AN_TabBar>(windowOf(task)), 0);

    // Dragged and released, the task's window is the same window.
    auto drag = SimulatedDrag::ofFloatingWindow(task);
    drag.moveTo(QPoint(500, 500));
    drag.release();

    ASSERT_TRUE(task->isFloating());
    EXPECT_EQ(visibleCount<AN_TabBar>(windowOf(task)), 0);
}

TEST_F(Decorations, TheIndicatorWindowAndTheBandAreTheOnesTheFactoryMakes)
{
    ProbeViewFactory::setReplaceIndicators(true);
    const auto workspaces = makeWorkspaceStack();
    auto* docked = makeView(QStringLiteral("docked"));
    auto* floating = makeView(QStringLiteral("floating"));
    workspaces.first->addDockWidget(docked, KDDockWidgets::Location_OnLeft);
    floatAt(floating, QRect(520, 40, 240, 200));

    auto* indicators = dynamic_cast<KDDockWidgets::Core::ClassicDropIndicatorOverlay*>(indicatorsOf(workspaces.first));
    ASSERT_NE(indicators, nullptr);
    auto* indicatorWindow = dynamic_cast<ProbeIndicatorWindow*>(indicators->indicatorWindow());
    ASSERT_NE(indicatorWindow, nullptr) << "the dock area's indicator window is the one the factory made";
    auto* band = widgetOf(indicators->rubberBand());
    ASSERT_NE(band, nullptr);
    EXPECT_TRUE(isProbeRubberBand(band));
    EXPECT_FALSE(indicatorWindow->isVisible());
    EXPECT_FALSE(band->isVisible());

    auto drag = SimulatedDrag::ofFloatingWindow(floating);
    const QPoint overDocked = docked->mapToGlobal(docked->rect().center());
    ASSERT_TRUE(drag.moveOnto(indicators, overDocked, KDDockWidgets::DropLocation_Left));

    EXPECT_TRUE(indicatorWindow->isVisible());
    EXPECT_GT(indicatorWindow->hoverCount(), 0) << "the library asks the factory's window what is under the cursor";
    EXPECT_TRUE(band->isVisible());
    const QRect bandInWorkspace(placeIn(band, workspaces.first), band->size());
    EXPECT_LE(bandInWorkspace.right(), workspaces.first->width() / 2 + 8)
        << "the band marks the half where the dock widget would land";
    EXPECT_GE(bandInWorkspace.height(), workspaces.first->height() / 2);

    drag.release();

    EXPECT_FALSE(indicatorWindow->isVisible());
    EXPECT_FALSE(band->isVisible());
    EXPECT_FALSE(floating->isFloating());
    EXPECT_LT(floating->mapToGlobal(QPoint(0, 0)).x(), docked->mapToGlobal(QPoint(0, 0)).x());
}

// A double click on a tab floats its view unless the dock area the tab is in is locked: a workspace's lock refuses it
// in that workspace alone, and the whole layout's lock - the indicators inhibited - everywhere.
TEST_F(Decorations, ADoubleClickIsRefusedInALockedWorkspaceOnly)
{
    const auto workspaces = makeWorkspaceStack();
    const auto dockTwo = [this](MainWindow* workspace, const QString& name) {
        auto* view = makeView(name);
        auto* tab = makeView(name + QStringLiteral(".tab"));
        workspace->addDockWidget(view, KDDockWidgets::Location_OnLeft);
        view->addDockWidgetAsTab(tab);
        return tab;
    };
    DockWidget* const lockedTab = dockTwo(workspaces.first, QStringLiteral("locked"));
    DockWidget* const freeTab = dockTwo(workspaces.second, QStringLiteral("free"));
    settle();
    // Double-clicks the tab of a dock widget where a person does, its workspace on screen.
    const auto doubleClick = [&workspaces](MainWindow* workspace, DockWidget* tab) {
        workspaces.show(workspace);
        for (AN_TabBar* bar : workspace->findChildren<AN_TabBar*>())
        {
            for (int index = 0; index < bar->count(); ++index)
            {
                if (bar->isVisible() && bar->tabText(index) == tab->title())
                {
                    // What a double click delivers: a press, a release, the double click and its release.
                    const QPoint at = bar->tabRect(index).center();
                    for (const QEvent::Type type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease,
                                                    QEvent::MouseButtonDblClick, QEvent::MouseButtonRelease})
                    {
                        const bool release = type == QEvent::MouseButtonRelease;
                        QMouseEvent event(type, QPointF(at), QPointF(bar->mapToGlobal(at)), Qt::LeftButton,
                                          release ? Qt::NoButton : Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(bar, &event);
                    }
                    settle();
                    return true;
                }
            }
        }
        return false;
    };

    an::ui::setDockAreaLocked(*workspaces.first, true);
    EXPECT_TRUE(an::ui::layoutChangesLockedAt(*lockedTab));
    EXPECT_FALSE(an::ui::layoutChangesLockedAt(*freeTab));
    ASSERT_TRUE(doubleClick(workspaces.first, lockedTab));
    EXPECT_FALSE(lockedTab->isFloating()) << "a double click floated a view of a locked workspace";
    ASSERT_TRUE(doubleClick(workspaces.second, freeTab));
    EXPECT_TRUE(freeTab->isFloating()) << "a double click did not float a view of a free workspace";
    an::ui::setDockAreaLocked(*workspaces.first, false);
    EXPECT_FALSE(an::ui::layoutChangesLockedAt(*lockedTab));
    EXPECT_FALSE(an::ui::layoutChangesLockedAt(*freeTab)) << "a floating window belongs to no dock area";

    // The whole layout locked, no double click floats a view anywhere.
    KDDockWidgets::Config::self().setDropIndicatorsInhibited(true);
    EXPECT_TRUE(an::ui::layoutChangesLockedAt(*lockedTab));
    EXPECT_TRUE(an::ui::layoutChangesLockedAt(*freeTab));
    ASSERT_TRUE(doubleClick(workspaces.first, lockedTab));
    EXPECT_FALSE(lockedTab->isFloating());
    KDDockWidgets::Config::self().setDropIndicatorsInhibited(false);
}

} // namespace an::tests::docking
