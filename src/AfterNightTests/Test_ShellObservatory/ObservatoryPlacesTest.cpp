// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// The Observatory window's places as a person moves between them: the readout beside an open image, the rail that
// selects a place, the shortcuts with the menu bar hidden, Home's actions, and the place the window keeps for the next
// start.

#include "ObservatoryWindowCase.h"

#include "chrome/MenuBarOnAlt.h"
#include "pages/HomePage.h"

#include "actions/ActionCatalogue.h"
#include "actions/ActionIds.h"
#include "components/AnIconRail.h"
#include "components/AnReadoutColumn.h"
#include "components/RailItem.h"
#include "controls/IAppContext.h"
#include "controls/ImageViewControl.h"
#include "controls/DashboardPreferences.h"
#include "controls/HomeQuickActions.h"
#include "controls/NewSequenceControl.h"
#include "controls/settings/SettingsKeys.h"
#include "core/ApplicationCore.h"
#include "core/IShell.h"

#include <QAbstractButton>
#include <QApplication>
#include <QFileDialog>
#include <QMenuBar>
#include <QRect>
#include <QStackedWidget>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <memory>

namespace an::tests::observatory
{
namespace
{

using ObservatoryWindow = ObservatoryWindowCase;

/// The item the rail shows under an id; a default item when it shows none.
[[nodiscard]] an::ui::RailItem railItem(const an::ui::AnIconRail& rail, const QString& id)
{
    const std::vector<an::ui::RailItem>& items = rail.items();
    const auto found =
        std::find_if(items.begin(), items.end(), [&id](const an::ui::RailItem& item) { return item.id == id; });
    return found != items.end() ? *found : an::ui::RailItem{};
}

/// Clicks a rail item where a person clicks it.
void clickRail(an::ui::AnIconRail& rail, const char* id)
{
    const QRect place = rail.itemRect(QString::fromLatin1(id));
    ASSERT_TRUE(place.isValid()) << "the rail shows no item " << id;
    QTest::mouseClick(&rail, Qt::LeftButton, Qt::NoModifier, place.center());
    QCoreApplication::processEvents();
}

// An image opened shows the workspace and, beside it, the readout of that image: the column names the view. Home,
// reached by the rail with the image still open, shows no readout; the workspace shows it again.
TEST_F(ObservatoryWindow, OpenImageShowsTheWorkspaceAndTheReadout)
{
    EXPECT_FALSE(window().rightColumn()->isVisible()) << "the readout shows beside Home with no image open";
    ImageViewControl* const view = openView(QStringLiteral("open-image-shows-the-readout"));
    ASSERT_NE(view, nullptr);
    EXPECT_TRUE(window().isWorkspaceShown());
    EXPECT_TRUE(window().rightColumn()->isVisible());
    ASSERT_NE(window().readoutColumn(), nullptr);
    EXPECT_TRUE(window().rightColumn()->isAncestorOf(window().readoutColumn()));
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() {
        return window().readoutColumn()->viewName() == QString::fromUtf8(view->getUniqueName());
    })) << "the readout names "
        << window().readoutColumn()->viewName().toStdString();
    // Not beside Home, though the image is open.
    clickRail(*window().rail(), an::ui::observatory::ObservatoryWindow::kRailHome);
    ASSERT_TRUE(window().isHomeShown());
    EXPECT_FALSE(window().rightColumn()->isVisible()) << "the readout shows beside Home";
    clickRail(*window().rail(), an::ui::observatory::ObservatoryWindow::kRailWorkspace);
    ASSERT_TRUE(window().isWorkspaceShown());
    EXPECT_TRUE(window().rightColumn()->isVisible());
}

// The rail lists Home, the workspace and Integration at its top and the Session Console and Settings at its foot; a
// click on a place shows it and marks it, the workspace only while an image is open, and the Console's item opens and
// closes the console.
TEST_F(ObservatoryWindow, RailSelectsPlaces)
{
    an::ui::AnIconRail& rail = *window().rail();
    using Window = an::ui::observatory::ObservatoryWindow;
    EXPECT_EQ(railItem(rail, QString::fromLatin1(Window::kRailHome)).section, an::ui::RailSection::Place);
    EXPECT_EQ(railItem(rail, QString::fromLatin1(Window::kRailWorkspace)).section, an::ui::RailSection::Place);
    EXPECT_EQ(railItem(rail, QString::fromLatin1(Window::kRailIntegration)).section, an::ui::RailSection::Place);
    EXPECT_EQ(railItem(rail, QString::fromLatin1(Window::kRailConsole)).section, an::ui::RailSection::Foot);
    EXPECT_EQ(railItem(rail, QString::fromLatin1(Window::kRailSettings)).section, an::ui::RailSection::Foot);
    EXPECT_EQ(railItem(rail, QString::fromLatin1(Window::kRailWorkspace)).text, QStringLiteral("Workspace 1"));
    EXPECT_TRUE(railItem(rail, QString::fromLatin1(Window::kRailHome)).selected);

    // With no image open the workspace is not a place to go to.
    clickRail(rail, Window::kRailWorkspace);
    EXPECT_TRUE(window().isHomeShown());

    ImageViewControl* const view = openView(QStringLiteral("rail-selects-places"));
    ASSERT_NE(view, nullptr);
    EXPECT_TRUE(railItem(rail, QString::fromLatin1(Window::kRailWorkspace)).selected);
    EXPECT_FALSE(railItem(rail, QString::fromLatin1(Window::kRailHome)).selected);

    clickRail(rail, Window::kRailHome);
    EXPECT_TRUE(window().isHomeShown());
    EXPECT_TRUE(railItem(rail, QString::fromLatin1(Window::kRailHome)).selected);
    EXPECT_FALSE(railItem(rail, QString::fromLatin1(Window::kRailWorkspace)).selected);

    clickRail(rail, Window::kRailWorkspace);
    EXPECT_TRUE(window().isWorkspaceShown());
    EXPECT_TRUE(railItem(rail, QString::fromLatin1(Window::kRailWorkspace)).selected);

    clickRail(rail, Window::kRailConsole);
    EXPECT_TRUE(window().isSessionConsoleVisible());
    // A second click closes it.
    clickRail(rail, Window::kRailConsole);
    EXPECT_TRUE(an::tests::app::processEventsUntil([&]() {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        return !window().isSessionConsoleVisible();
    }));
}

// With no image open the workspace's item is off - drawn as one, and passed over by a click and by the keyboard - for
// Home is the place then; an image opened turns it on, and the last one closed turns it off again. The other places
// stay on.
TEST_F(ObservatoryWindow, TheWorkspaceIsOffWithNoImageOpen)
{
    an::ui::AnIconRail& rail = *window().rail();
    using Window = an::ui::observatory::ObservatoryWindow;
    const QString workspace = QString::fromLatin1(Window::kRailWorkspace);
    ASSERT_TRUE(views().empty());
    EXPECT_FALSE(railItem(rail, workspace).enabled) << "the workspace is on with no image open";
    EXPECT_TRUE(railItem(rail, QString::fromLatin1(Window::kRailHome)).enabled);
    EXPECT_TRUE(railItem(rail, QString::fromLatin1(Window::kRailIntegration)).enabled);

    ImageViewControl* const view = openView(QStringLiteral("workspace-off-with-no-image"));
    ASSERT_NE(view, nullptr);
    EXPECT_TRUE(railItem(rail, workspace).enabled) << "the workspace is off with an image open";

    core().viewService().removeViewControl(view, true);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    ASSERT_TRUE(views().empty());
    EXPECT_TRUE(window().isHomeShown());
    EXPECT_FALSE(railItem(rail, workspace).enabled) << "the workspace stays on once the last image is closed";
}

// With the menu bar hidden, a catalogue action's shortcut still reaches what it does: Ctrl+O opens the file dialog.
TEST_F(ObservatoryWindow, ShortcutsWorkWithTheMenuBarHidden)
{
    ASSERT_FALSE(window().menuBarOnAlt().isShown());
    ASSERT_TRUE(an::tests::app::activateWindow(window()));
    bool asked = false;
    const std::shared_ptr<an::tests::app::WindowPoll> poll = an::tests::app::answerWhenShown([&asked](QWidget* shown) {
        auto* const dialog = qobject_cast<QFileDialog*>(shown);
        if (dialog == nullptr)
        {
            return false;
        }
        asked = true;
        dialog->reject();
        return true;
    });
    QTest::keyClick(window().centre(), Qt::Key_O, Qt::ControlModifier);
    EXPECT_TRUE(an::tests::app::processEventsUntil([&asked]() { return asked; }, 5000))
        << "Ctrl+O did not reach Open with the menu bar hidden";
    poll->ended = true;
    EXPECT_FALSE(window().menuBarOnAlt().isShown());
}

// Home's quick action opens the New Sequence window, as the dashboard always did.
TEST_F(ObservatoryWindow, HomeOpensANewSequence)
{
    ASSERT_TRUE(window().isHomeShown());
    QAbstractButton* const button = window().homePage()->quickActions()->actionButton(
        QString::fromUtf8(DashboardPreferences::ACTION_ID_NEW_SEQUENCE));
    ASSERT_NE(button, nullptr);
    QTest::mouseClick(button, Qt::LeftButton);
    NewSequenceControl* opened = nullptr;
    EXPECT_TRUE(an::tests::app::processEventsUntil([&opened]() {
        for (QWidget* widget : QApplication::topLevelWidgets())
        {
            if (auto* const control = dynamic_cast<NewSequenceControl*>(widget);
                control != nullptr && control->isVisible())
            {
                opened = control;
            }
        }
        return opened != nullptr;
    }));
    if (opened != nullptr)
    {
        opened->close();
    }
}

// The window keeps where it is for the next start, in the settings store, as 1.1's window kept its own.
TEST_F(ObservatoryWindow, KeepsItsPlaceForTheNextStart)
{
    an::ui::IGlobalSettingsProvider* const settings = an::ui::appContext()->getGlobalSettings();
    ASSERT_NE(settings, nullptr);
    // Whatever an earlier window kept is forgotten first, so what is read is this window's place.
    for (const char* key : {SettingsKeys::INTERFACE_WINDOW_GEOMETRY_X, SettingsKeys::INTERFACE_WINDOW_GEOMETRY_WIDTH})
    {
        ASSERT_TRUE(settings->upsert(QString::fromLatin1(key), QStringLiteral("-1")));
    }
    window().keepGeometry();
    const QRect place = window().normalGeometry();
    EXPECT_EQ(settings->select(QString::fromLatin1(SettingsKeys::INTERFACE_WINDOW_GEOMETRY_WIDTH)),
              QString::number(place.width()));
    EXPECT_EQ(settings->select(QString::fromLatin1(SettingsKeys::INTERFACE_WINDOW_GEOMETRY_X)),
              QString::number(place.x()));
}

// The window opens at the next start where the last one was left: the place it had when it ended, as the application
// ends it, is the place the next window is shown at, as the application shows it, and not maximized.
TEST(NextStart, TheWindowOpensWhereTheLastOneWasLeft)
{
    const QRect left(37, 29, 1610, 905);
    {
        std::unique_ptr<RunningObservatory> running = startObservatory();
        ASSERT_NE(running, nullptr);
        an::ui::IGlobalSettingsProvider* const settings = running->core->globalSettings();
        ASSERT_NE(settings, nullptr);
        ASSERT_EQ(
            settings->select(QString::fromLatin1(SettingsKeys::INTERFACE_REMEMBER_WINDOW_SIZE), QStringLiteral("1")),
            QStringLiteral("1"))
            << "the window's place is not remembered by default";
        an::ui::observatory::ObservatoryWindow* const window = running->shell->window();
        window->setGeometry(left);
        QCoreApplication::processEvents();
        ASSERT_EQ(window->normalGeometry(), left) << "the platform did not put the window where it was asked";
        // As the application ends: the place kept, then the shell and the session ended.
        running->shell->saveGeometry();
        window->close();
        const an::Status shut = stopObservatory(std::move(running));
        ASSERT_TRUE(shut.ok()) << shut.message();
    }

    std::unique_ptr<RunningObservatory> next = startObservatory({}, FirstShow::WhereTheLastWasLeft);
    ASSERT_NE(next, nullptr);
    an::ui::observatory::ObservatoryWindow* const window = next->shell->window();
    QCoreApplication::processEvents();
    EXPECT_TRUE(window->isVisible());
    EXPECT_FALSE(window->isMaximized()) << "the window was left in a place and opened maximized";
    EXPECT_EQ(window->normalGeometry(), left) << "the window opened elsewhere than it was left";
    window->close();
    const an::Status shut = stopObservatory(std::move(next));
    EXPECT_TRUE(shut.ok()) << shut.message();
}

} // namespace
} // namespace an::tests::observatory
