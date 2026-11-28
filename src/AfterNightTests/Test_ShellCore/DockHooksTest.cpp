// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The one owner of the dock library's process-wide state: its configuration, set once before the first main window
/// is made, and its three hooks, which reach any number of subscribers through one dispatcher - a drag or an indicator
/// allowed only when every subscriber allows it, the end of a drag told to each with what the drag that ended named,
/// and a subscriber that leaves asked nothing more.

#include "ShellCoreTestSupport.h"

#include "core/ApplicationCore.h"
#include "views/DockHooks.h"

#include "controls/KDDockWidgetsHelper.h"

#include <gtest/gtest.h>

#include <kddockwidgets/Config.h>
#include <kddockwidgets/DockWidget.h>
#include <kddockwidgets/MainWindow.h>
#include <kddockwidgets/core/DockWidget.h>
#include <kddockwidgets/core/Draggable_p.h>
#include <kddockwidgets/core/DropArea.h>
#include <kddockwidgets/core/Group.h>
#include <kddockwidgets/core/MainWindow.h>
#include <kddockwidgets/core/Stack.h>
#include <kddockwidgets/core/TabBar.h>

#include <QByteArray>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLabel>
#include <QPointer>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QWidget>

#include <functional>
#include <memory>
#include <vector>

namespace
{

using an::tests::shellcore::ScopedStorageRoot;
using an::ui::shell::ApplicationCore;
using an::ui::shell::DockDrag;
using an::ui::shell::DockDrop;
using an::ui::shell::DockHooks;
using KDDockWidgets::Config;
using DockWidget = KDDockWidgets::QtWidgets::DockWidget;
using MainWindow = KDDockWidgets::QtWidgets::MainWindow;

void settleDocks()
{
    QCoreApplication::sendPostedEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

/// Two main windows in a window of their own, each with a dock widget, and a dock widget floating beside them: what a
/// case asks the hooks about. Everything is the case's and goes with it.
class DockHooksTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        // The application's core configures the library as it is made, before any window: the case makes one first,
        // as the application does.
        m_core = std::make_unique<ApplicationCore>();
        m_window = std::make_unique<QWidget>();
        m_window->resize(900, 600);
        m_first = new MainWindow(QStringLiteral("hooks.first"), {}, m_window.get());
        m_second = new MainWindow(QStringLiteral("hooks.second"), {}, m_window.get());
        m_first->setGeometry(QRect(0, 0, 450, 600));
        m_second->setGeometry(QRect(450, 0, 450, 600));
        m_inFirst = dockWidget(QStringLiteral("hooks.inFirst"));
        m_inSecond = dockWidget(QStringLiteral("hooks.inSecond"));
        m_floating = dockWidget(QStringLiteral("hooks.floating"));
        m_first->addDockWidget(m_inFirst, KDDockWidgets::Location_OnLeft);
        m_second->addDockWidget(m_inSecond, KDDockWidgets::Location_OnLeft);
        m_window->show();
        m_floating->open();
        settleDocks();
    }

    void TearDown() override
    {
        for (const QPointer<DockWidget>& dock : m_docks)
        {
            delete dock.data();
        }
        settleDocks();
        m_window.reset();
        settleDocks();
        m_core.reset();
    }

    DockWidget* dockWidget(const QString& name)
    {
        auto* dock = new DockWidget(name);
        dock->setWidget(new QLabel(name));
        m_docks.emplace_back(dock);
        return dock;
    }

    /// What a person pulls a docked dock widget by: the tab strip of its group.
    static KDDockWidgets::Core::Draggable* tabOf(DockWidget* dock)
    {
        KDDockWidgets::Core::Group* const group = dock->group();
        return group != nullptr && group->stack() != nullptr ? group->stack()->tabBar() : nullptr;
    }

    QTemporaryDir m_root;
    ScopedStorageRoot m_scopedRoot{m_root.path()};
    std::unique_ptr<ApplicationCore> m_core;
    std::unique_ptr<QWidget> m_window;
    MainWindow* m_first = nullptr;
    MainWindow* m_second = nullptr;
    DockWidget* m_inFirst = nullptr;
    DockWidget* m_inSecond = nullptr;
    DockWidget* m_floating = nullptr;
    std::vector<QPointer<DockWidget>> m_docks;
};

} // namespace

// The library is configured for the decorations once, before the first main window: the flags the decorations are
// drawn for, a dragged window at 0.7 of its opacity, no dock widget smaller than 100 x 100, and the decorations' own
// view factory. Asking again changes nothing.
TEST_F(DockHooksTest, ConfiguresTheLibraryOnceForTheDecorations)
{
    ASSERT_TRUE(DockHooks::isConfigured());

    const Config::Flags flags = Config::self().flags();
    for (const Config::Flag flag :
         {Config::Flag_HideTitleBarWhenTabsVisible, Config::Flag_AlwaysShowTabs, Config::Flag_AllowReorderTabs,
          Config::Flag_TabsHaveCloseButton, Config::Flag_ShowButtonsOnTabBarIfTitleBarHidden,
          Config::Flag_AllowSwitchingTabsViaMenu, Config::Flag_TitleBarIsFocusable})
    {
        EXPECT_TRUE(flags.testFlag(flag)) << "flag " << static_cast<int>(flag);
    }
#if defined(Q_OS_WIN)
    // The library keeps the native title bar on Windows; on X11 it drops it, and on Wayland it forces it.
    EXPECT_TRUE(flags.testFlag(Config::Flag_NativeTitleBar));
#endif
    EXPECT_DOUBLE_EQ(Config::self().draggedWindowOpacity(), 0.7);
    EXPECT_EQ(Config::self().absoluteWidgetMinSize(), QSize(100, 100));
    EXPECT_NE(dynamic_cast<AN_ViewFactory*>(Config::self().viewFactory()), nullptr);

    // Set once: what a later call would set again is left as it is.
    Config::self().setDraggedWindowOpacity(0.5);
    DockHooks::configure();
    EXPECT_DOUBLE_EQ(Config::self().draggedWindowOpacity(), 0.5);
    Config::self().setDraggedWindowOpacity(0.7);
}

// The three hooks the library calls are the dispatcher's, and with no subscriber it allows every drag and indicator.
TEST_F(DockHooksTest, TheLibrarysHooksAreTheDispatchersAndAllowEverythingWithNoSubscriber)
{
    ASSERT_NE(Config::self().dragAboutToStartFunc(), nullptr);
    ASSERT_NE(Config::self().dropIndicatorAllowedFunc(), nullptr);
    ASSERT_NE(Config::self().dragEndedFunc(), nullptr);

    KDDockWidgets::Core::Draggable* const tab = tabOf(m_inFirst);
    ASSERT_NE(tab, nullptr);
    EXPECT_TRUE(Config::self().dragAboutToStartFunc()(tab));
    EXPECT_TRUE(DockHooks::allowsDrop(DockDrop{.location = KDDockWidgets::DropLocation_Left, .mainWindow = m_first}));
}

// A drag is allowed only when every subscriber allows it, and each is asked about the main window the dragged widget is
// in and the dock widget it carries: one subscriber refusing the first main window's drags refuses those alone.
TEST_F(DockHooksTest, ADragIsAllowedOnlyWhenEverySubscriberAllowsIt)
{
    std::vector<QString> asked;
    const DockHooks::Subscription allowing = DockHooks::subscribe({.dragAboutToStart = [&asked](const DockDrag& drag) {
        asked.push_back(drag.dockWidget != nullptr ? drag.dockWidget->uniqueName() : QStringLiteral("none"));
        return true;
    }});
    MainWindow* const first = m_first;
    const DockHooks::Subscription refusing =
        DockHooks::subscribe({.dragAboutToStart = [first](const DockDrag& drag) { return drag.mainWindow != first; }});

    KDDockWidgets::Core::Draggable* const inFirst = tabOf(m_inFirst);
    KDDockWidgets::Core::Draggable* const inSecond = tabOf(m_inSecond);
    ASSERT_NE(inFirst, nullptr);
    ASSERT_NE(inSecond, nullptr);

    EXPECT_FALSE(Config::self().dragAboutToStartFunc()(inFirst));
    EXPECT_TRUE(Config::self().dragAboutToStartFunc()(inSecond));
    EXPECT_EQ(asked, (std::vector<QString>{QStringLiteral("hooks.inFirst"), QStringLiteral("hooks.inSecond")}));
}

// An indicator is allowed only when every subscriber allows it; a floating window's dock area belongs to no main
// window.
TEST_F(DockHooksTest, AnIndicatorIsAllowedOnlyWhenEverySubscriberAllowsIt)
{
    MainWindow* const second = m_second;
    const DockHooks::Subscription allowing =
        DockHooks::subscribe({.dropIndicatorAllowed = [](const DockDrop&) { return true; }});
    const DockHooks::Subscription refusing = DockHooks::subscribe(
        {.dropIndicatorAllowed = [second](const DockDrop& drop) { return drop.mainWindow != second; }});

    const KDDockWidgets::Core::DockWidget::List none;
    KDDockWidgets::Core::DropArea* const firstArea = m_first->mainWindow()->dropArea();
    KDDockWidgets::Core::DropArea* const secondArea = m_second->mainWindow()->dropArea();
    EXPECT_TRUE(Config::self().dropIndicatorAllowedFunc()(KDDockWidgets::DropLocation_Left, none, none, firstArea));
    EXPECT_FALSE(Config::self().dropIndicatorAllowedFunc()(KDDockWidgets::DropLocation_Left, none, none, secondArea));
    EXPECT_TRUE(DockHooks::allowsDrop(DockDrop{.location = KDDockWidgets::DropLocation_Center, .mainWindow = nullptr}));
}

// The library tells the end of a drag with nothing: each subscriber is told what the drag the library last allowed
// named, once.
TEST_F(DockHooksTest, TheEndOfADragIsToldToEverySubscriberWithWhatTheDragNamed)
{
    std::vector<QString> ended;
    const auto note = [&ended](const DockDrag& drag) {
        ended.push_back((drag.mainWindow != nullptr ? drag.mainWindow->uniqueName() : QStringLiteral("none")) +
                        QLatin1Char('/') +
                        (drag.dockWidget != nullptr ? drag.dockWidget->uniqueName() : QStringLiteral("none")));
    };
    const DockHooks::Subscription one = DockHooks::subscribe({.dragEnded = note});
    const DockHooks::Subscription two = DockHooks::subscribe({.dragEnded = note});

    KDDockWidgets::Core::Draggable* const tab = tabOf(m_inSecond);
    ASSERT_NE(tab, nullptr);
    ASSERT_TRUE(Config::self().dragAboutToStartFunc()(tab));
    // The library asks at every move while the button is down; the end is told once.
    ASSERT_TRUE(Config::self().dragAboutToStartFunc()(tab));
    Config::self().dragEndedFunc()();

    EXPECT_EQ(ended, (std::vector<QString>{QStringLiteral("hooks.second/hooks.inSecond"),
                                           QStringLiteral("hooks.second/hooks.inSecond")}));
}

// A subscriber that leaves - its subscription reset or gone - is asked nothing more, and the others still are.
TEST_F(DockHooksTest, ASubscriberThatLeavesIsAskedNothingMore)
{
    int firstAsked = 0;
    int secondAsked = 0;
    DockHooks::Subscription first = DockHooks::subscribe({.dragAboutToStart = [&firstAsked](const DockDrag&) {
        ++firstAsked;
        return false;
    }});
    auto second = std::make_unique<DockHooks::Subscription>(
        DockHooks::subscribe({.dragAboutToStart = [&secondAsked](const DockDrag&) {
            ++secondAsked;
            return true;
        }}));

    EXPECT_FALSE(DockHooks::allowsDrag(DockDrag{.mainWindow = m_first}));
    EXPECT_EQ(firstAsked, 1);
    EXPECT_EQ(secondAsked, 1);

    first.reset();
    EXPECT_FALSE(first.active());
    EXPECT_TRUE(DockHooks::allowsDrag(DockDrag{.mainWindow = m_first}));
    EXPECT_EQ(firstAsked, 1);
    EXPECT_EQ(secondAsked, 2);

    second.reset();
    EXPECT_TRUE(DockHooks::allowsDrag(DockDrag{.mainWindow = m_first}));
    EXPECT_EQ(secondAsked, 2);
}

// The main window a widget is in is its first parent that is one, short of a window of its own: a floating window
// belongs to none, though the library parents it to a main window.
// One saved layout holds every dock area and every floating window. Applied, a name it holds is the dock widget of
// that name, moved to where the layout has it and not destroyed though it deletes itself when closed; a name no dock
// widget has is the one the resolver answers, and one the resolver answers nothing for is skipped. Bytes that are no
// layout, and a layout that holds a dock area the process lacks, are not applied and move nothing.
TEST_F(DockHooksTest, ASavedLayoutPutsBackTheDockWidgetsItNamesAndAsksForTheOnesItDoesNotFind)
{
    // The second dock area holds two dock widgets side by side; one of them deletes itself when closed, as a view.
    auto* const selfDeleting =
        new DockWidget(QStringLiteral("hooks.selfDeleting"), KDDockWidgets::DockWidgetOption_DeleteOnClose);
    selfDeleting->setWidget(new QLabel(QStringLiteral("self")));
    m_docks.emplace_back(selfDeleting);
    m_second->addDockWidget(selfDeleting, KDDockWidgets::Location_OnRight);
    settleDocks();
    ASSERT_NE(m_inSecond->group(), selfDeleting->group());

    const QByteArray layout = DockHooks::saveLayout();
    ASSERT_FALSE(layout.isEmpty());
    EXPECT_EQ(DockHooks::mainWindowsOf(layout),
              (QStringList{QStringLiteral("hooks.first"), QStringLiteral("hooks.second")}));
    EXPECT_TRUE(DockHooks::mainWindowsOf(QByteArrayLiteral("not a layout")).isEmpty());

    // The arrangement changes: everything as tabs of the first dock area. One dock widget is destroyed, and another
    // made under a name the layout does not know stands for it.
    m_inFirst->addDockWidgetAsTab(selfDeleting);
    m_inFirst->addDockWidgetAsTab(m_inSecond);
    settleDocks();
    delete m_inSecond;
    m_inSecond = nullptr;
    settleDocks();
    DockWidget* const standIn = dockWidget(QStringLiteral("hooks.standIn"));
    const QPointer<DockWidget> selfDeletingGuard(selfDeleting);

    QStringList asked;
    ASSERT_TRUE(DockHooks::restoreLayout(layout, [&](const QString& name) -> DockWidget* {
        asked.append(name);
        return name == QStringLiteral("hooks.inSecond") ? standIn : nullptr;
    }));
    settleDocks();

    // The library may ask for a name more than once; it asks for no name a dock widget has.
    asked.removeDuplicates();
    EXPECT_EQ(asked, QStringList{QStringLiteral("hooks.inSecond")})
        << "a name a dock widget has is that dock widget, and is not asked for";
    ASSERT_FALSE(selfDeletingGuard.isNull()) << "a dock widget on screen was destroyed by the layout that moved it";
    EXPECT_EQ(DockHooks::mainWindowHolding(selfDeleting), m_second);
    EXPECT_EQ(DockHooks::mainWindowHolding(standIn), m_second);
    EXPECT_NE(standIn->group(), selfDeleting->group());
    EXPECT_EQ(DockHooks::mainWindowHolding(m_inFirst), m_first);
    EXPECT_TRUE(selfDeleting->options() & KDDockWidgets::DockWidgetOption_DeleteOnClose)
        << "the dock widget deletes itself when closed again, once the layout is applied";
    EXPECT_EQ(Config::self().dockWidgetFactoryFunc(), nullptr) << "the resolver outlived the layout it answered";

    // A name nothing stands for is skipped, and the layout is applied all the same.
    delete standIn;
    settleDocks();
    EXPECT_TRUE(DockHooks::restoreLayout(layout, {}));
    settleDocks();
    EXPECT_EQ(DockHooks::mainWindowHolding(selfDeleting), m_second);

    // What is no layout, and a layout of a dock area that is not there, move nothing.
    m_inFirst->addDockWidgetAsTab(selfDeleting);
    settleDocks();
    EXPECT_FALSE(DockHooks::restoreLayout(QByteArrayLiteral("{\"mainWindows\": 3}"), {}));
    QByteArray elsewhere = layout;
    elsewhere.replace("\"hooks.second\"", "\"hooks.absent\"");
    EXPECT_FALSE(DockHooks::restoreLayout(elsewhere, {}));
    settleDocks();
    EXPECT_EQ(DockHooks::mainWindowHolding(selfDeleting), m_first)
        << "a layout that was not applied moved a dock widget";
}

namespace
{

/// A saved layout with one change made to every object of it `change` takes: what a file that was damaged, edited or
/// made by hand holds.
[[nodiscard]] QJsonValue changed(const QJsonValue& value, const std::function<void(QJsonObject&)>& change)
{
    if (value.isArray())
    {
        QJsonArray made;
        for (const QJsonValue& entry : value.toArray())
        {
            made.append(changed(entry, change));
        }
        return made;
    }
    if (value.isObject())
    {
        QJsonObject made;
        const QJsonObject from = value.toObject();
        for (auto entry = from.begin(); entry != from.end(); ++entry)
        {
            made.insert(entry.key(), changed(entry.value(), change));
        }
        change(made);
        return made;
    }
    return value;
}

[[nodiscard]] QByteArray changedLayout(const QByteArray& layout, const std::function<void(QJsonObject&)>& change)
{
    const QJsonDocument read = QJsonDocument::fromJson(layout);
    return QJsonDocument(changed(read.object(), change).toObject()).toJson(QJsonDocument::Compact);
}

} // namespace

// A saved layout names the dock areas' affinities, and the library gives a dock area the ones its layout names. A
// layout whose dock area has other affinities than the area has now is not applied: a file would otherwise decide
// which dock widgets a dock area takes.
TEST_F(DockHooksTest, ALayoutThatGivesADockAreaOtherAffinitiesIsNotApplied)
{
    const QByteArray layout = DockHooks::saveLayout();
    ASSERT_FALSE(layout.isEmpty());
    const QStringList before = m_second->affinities();
    const QByteArray other = changedLayout(layout, [](QJsonObject& object) {
        if (object.value(QLatin1String("uniqueName")).toString() == QLatin1String("hooks.second") &&
            object.contains(QLatin1String("multiSplitterLayout")))
        {
            object.insert(QLatin1String("affinities"), QJsonArray{QStringLiteral("from-a-file")});
        }
    });
    ASSERT_NE(other, layout) << "the layout names no dock area to change";

    EXPECT_FALSE(DockHooks::restoreLayout(other, {})) << "a layout that changes a dock area's affinities was applied";
    settleDocks();
    EXPECT_EQ(m_second->affinities(), before) << "a file changed which dock widgets a dock area takes";
}

// A layout is a file of a project's folder. One that is damaged, edited or made by hand is found out before the
// library reads it, said, and not applied, and nothing moves: the library reads the arrangement of its splitters
// outside the place it catches a wrong type, reaches the dock area a placeholder names without looking whether there
// is one, and makes a widget for every entry however many there are. The layout the library itself writes has no
// problem and is applied as before.
TEST_F(DockHooksTest, ALayoutThatIsDamagedOrMadeByHandIsFoundOutAndNotApplied)
{
    // Two dock widgets side by side in the second dock area, two as tabs in the first, and one floating.
    DockWidget* const beside = dockWidget(QStringLiteral("hooks.beside"));
    m_second->addDockWidget(beside, KDDockWidgets::Location_OnRight);
    DockWidget* const tabbed = dockWidget(QStringLiteral("hooks.tabbed"));
    m_inFirst->addDockWidgetAsTab(tabbed);
    DockWidget* const floats = dockWidget(QStringLiteral("hooks.floats"));
    floats->setFloating(true);
    settleDocks();
    const QByteArray layout = DockHooks::saveLayout();
    ASSERT_FALSE(layout.isEmpty());
    ASSERT_TRUE(DockHooks::layoutProblem(layout).isEmpty())
        << "the layout the library writes is refused: " << DockHooks::layoutProblem(layout).toStdString();

    struct Damage
    {
        const char* what;
        std::function<void(QJsonObject&)> change;
    };
    const auto isItem = [](const QJsonObject& object) { return object.contains(QLatin1String("sizingInfo")); };
    const std::vector<Damage> damages = {
        {"a place in a dock area the layout does not hold",
         [](QJsonObject& object) {
             if (object.contains(QLatin1String("mainWindowUniqueName")) && object.contains(QLatin1String("itemIndex")))
             {
                 object.insert(QLatin1String("mainWindowUniqueName"), QStringLiteral("hooks.nowhere"));
             }
         }},
        {"a place in a floating window the layout does not hold",
         [](QJsonObject& object) {
             if (object.contains(QLatin1String("indexOfFloatingWindow")))
             {
                 object.insert(QLatin1String("indexOfFloatingWindow"), 41);
             }
         }},
        {"a tab below any a group has",
         [](QJsonObject& object) {
             if (object.contains(QLatin1String("tabIndex")))
             {
                 object.insert(QLatin1String("tabIndex"), -5);
             }
         }},
        {"a group that shows a tab it does not have",
         [](QJsonObject& object) {
             if (object.contains(QLatin1String("currentTabIndex")))
             {
                 object.insert(QLatin1String("currentTabIndex"), 99);
             }
         }},
        {"an item that says whether it is shown in words",
         [isItem](QJsonObject& object) {
             if (isItem(object))
             {
                 object.insert(QLatin1String("isVisible"), QStringLiteral("yes"));
             }
         }},
        {"an item whose size is a number",
         [isItem](QJsonObject& object) {
             if (isItem(object))
             {
                 object.insert(QLatin1String("sizingInfo"), 12);
             }
         }},
        {"an item with what is below it as an object",
         [isItem](QJsonObject& object) {
             if (isItem(object) && object.contains(QLatin1String("children")))
             {
                 object.insert(QLatin1String("children"), QJsonObject{{QStringLiteral("first"), 1}});
             }
         }},
        {"an item with an orientation there is none of",
         [isItem](QJsonObject& object) {
             if (isItem(object) && object.contains(QLatin1String("orientation")))
             {
                 object.insert(QLatin1String("orientation"), QStringLiteral("sideways"));
             }
         }},
        {"an item that shows a group the layout does not hold",
         [isItem](QJsonObject& object) {
             if (isItem(object) && !object.value(QLatin1String("guestId")).toString().isEmpty())
             {
                 object.insert(QLatin1String("guestId"), QStringLiteral("no-such-group"));
             }
         }},
        {"an arrangement nested deeper than one is",
         [](QJsonObject& object) {
             if (object.contains(QLatin1String("layout")) && object.contains(QLatin1String("frames")))
             {
                 QJsonObject nested = object.value(QLatin1String("layout")).toObject();
                 for (int level = 0; level < 200; ++level)
                 {
                     QJsonObject above = nested;
                     above.insert(QLatin1String("isContainer"), true);
                     above.insert(QLatin1String("children"), QJsonArray{nested});
                     nested = above;
                 }
                 object.insert(QLatin1String("layout"), nested);
             }
         }},
        {"more dock widgets than a window has",
         [](QJsonObject& object) {
             if (object.contains(QLatin1String("allDockWidgets")))
             {
                 QJsonArray many = object.value(QLatin1String("allDockWidgets")).toArray();
                 const QJsonValue one =
                     many.isEmpty() ? QJsonValue(QJsonObject{{QStringLiteral("uniqueName"), QStringLiteral("x")}})
                                    : many.first();
                 while (many.size() <= 5000)
                 {
                     many.append(one);
                 }
                 object.insert(QLatin1String("allDockWidgets"), many);
             }
         }},
        {"a dock area named twice",
         [](QJsonObject& object) {
             if (object.contains(QLatin1String("mainWindows")))
             {
                 QJsonArray areas = object.value(QLatin1String("mainWindows")).toArray();
                 areas.append(areas.first());
                 object.insert(QLatin1String("mainWindows"), areas);
             }
         }},
    };

    // The arrangement is changed, so a layout that was applied would be seen to move something back.
    m_inFirst->addDockWidgetAsTab(beside);
    settleDocks();
    ASSERT_EQ(DockHooks::mainWindowHolding(beside), m_first);
    for (const Damage& damage : damages)
    {
        SCOPED_TRACE(damage.what);
        const QByteArray damaged = changedLayout(layout, damage.change);
        ASSERT_NE(QJsonDocument::fromJson(damaged), QJsonDocument::fromJson(layout))
            << "the layout holds nothing this damage changes";
        EXPECT_FALSE(DockHooks::layoutProblem(damaged).isEmpty()) << "the damage was not found out";
        EXPECT_FALSE(DockHooks::restoreLayout(damaged, {}));
        settleDocks();
        EXPECT_EQ(DockHooks::mainWindowHolding(beside), m_first) << "a layout that was not applied moved a dock widget";
        EXPECT_EQ(Config::self().dockWidgetFactoryFunc(), nullptr);
    }

    // The layout as it was written is applied.
    EXPECT_TRUE(DockHooks::restoreLayout(layout, {}));
    settleDocks();
    EXPECT_EQ(DockHooks::mainWindowHolding(beside), m_second);
    EXPECT_EQ(tabbed->group(), m_inFirst->group());
    EXPECT_TRUE(floats->isFloating());
}

// A dock widget that deletes itself when closed and has lost its guest - a view deleted from under it - is in no
// layout taken afterwards, and a layout that names it is applied without it: the library would write it as a closed
// dock widget and show a guest it does not have.
TEST_F(DockHooksTest, ADockWidgetThatLostItsGuestIsDestroyedBeforeALayoutIsTakenOrApplied)
{
    const auto makeViewLike = [this](const QString& name) {
        auto* const dock = new DockWidget(name, KDDockWidgets::DockWidgetOption_DeleteOnClose);
        dock->setWidget(new QLabel(name));
        m_docks.emplace_back(dock);
        m_second->addDockWidget(dock, KDDockWidgets::Location_OnRight);
        return QPointer<DockWidget>(dock);
    };
    const QPointer<DockWidget> named = makeViewLike(QStringLiteral("hooks.namedByALayout"));
    const QPointer<DockWidget> unnamed = makeViewLike(QStringLiteral("hooks.inNoLayout"));
    settleDocks();
    const QByteArray layout = DockHooks::saveLayout();
    ASSERT_TRUE(layout.contains("\"hooks.namedByALayout\""));

    // The guests go, as views deleted and not closed do; the dock widgets stay behind.
    delete named->findChild<QLabel*>();
    delete unnamed->findChild<QLabel*>();
    settleDocks();
    ASSERT_FALSE(named.isNull());

    // The layout that names one of them is applied without it.
    EXPECT_TRUE(DockHooks::restoreLayout(layout, {}));
    settleDocks();
    EXPECT_TRUE(named.isNull()) << "a dock widget with no guest outlived the layout that names it";
    EXPECT_TRUE(unnamed.isNull());
    EXPECT_EQ(DockHooks::mainWindowHolding(m_inSecond), m_second);

    // And one left behind since is in no layout taken afterwards.
    const QPointer<DockWidget> later = makeViewLike(QStringLiteral("hooks.leftBehindLater"));
    settleDocks();
    delete later->findChild<QLabel*>();
    settleDocks();
    const QByteArray after = DockHooks::saveLayout();
    EXPECT_TRUE(later.isNull());
    EXPECT_FALSE(after.contains("\"hooks.leftBehindLater\""));
    // A dock widget that keeps itself when closed is not the hooks' to destroy, guest or no guest.
    EXPECT_NE(m_floating, nullptr);
    EXPECT_TRUE(after.contains("\"hooks.floating\""));
}

TEST_F(DockHooksTest, FindsTheMainWindowAWidgetIsInAndNoneForAFloatingWindow)
{
    EXPECT_EQ(DockHooks::mainWindowHolding(m_inFirst), m_first);
    EXPECT_EQ(DockHooks::mainWindowHolding(m_inSecond->widget()), m_second);
    ASSERT_TRUE(m_floating->isFloating());
    EXPECT_EQ(DockHooks::mainWindowHolding(m_floating), nullptr);
    EXPECT_EQ(DockHooks::mainWindowHolding(nullptr), nullptr);
}
