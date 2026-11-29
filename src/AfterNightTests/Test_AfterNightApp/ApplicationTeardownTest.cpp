// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// The application's teardown in its own order: each case starts the Observatory shell as the application starts it,
// over a core and a session of its own, uses its window and ends it as the application ends - the window gone before
// the session is shut down.

#include "fixtures/AppTestSupport.h"
#include "Test_ControlsSeams/FreedMemoryQuarantine.h"
#include "app/ApplicationStart.h"
#include "core/ApplicationSession.h"
#include "core/IShell.h"
#include "core/ShellRegistry.h"
#include "core/ApplicationCore.h"
#include "actions/ProcessMenuModel.h"
#include "app/ExtensionHostManager.h"
#include "app/ExtensionSdkService.h"
#include "controls/IAppContext.h"
#include "controls/ImageViewControl.h"
#include "controls/settings/SettingsKeys.h"
#include "services/ExtensionService.h"
#include "session/ImageDocument.h"

#include <AfterNightConsumerRuntime/EngineSession.h>
#include <AfterNightConsumerRuntime/ImageAsset.h>

// The console's header names the logger's levels without including it.
#include <AfterNightPlatform/Logging.h>

#include "controls/LogViewerControl.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QPointer>
#include <QProcessEnvironment>
#include <QThreadPool>
#include <QWidget>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <future>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

namespace
{

/// The Observatory shell started as the application starts it, over the core and the session the case owns.
an::ui::StartedApplication startShell(an::ui::shell::ApplicationCore& core, an::ui::ApplicationSession& session)
{
    core.setApplicationSession(&session);
    an::ui::shell::ShellRegistry registry;
    an::ui::registerApplicationShells(registry);
    return an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});
}

/// Finds the installed extensions again, as after an install, and leaves what the worker found posted for the GUI
/// thread and not delivered. The pool is held to one thread behind a job of the case's while the refresh's timer
/// fires, so the discovery cannot run yet; then the event loop is left alone and the pool is let run to its end.
void leaveARefreshedDiscoveryPosted(an::ui::shell::ApplicationCore& core)
{
    QThreadPool* const pool = QThreadPool::globalInstance();
    pool->waitForDone();
    QCoreApplication::processEvents();
    const int threads = pool->maxThreadCount();
    pool->setMaxThreadCount(1);
    std::promise<void> release;
    const std::shared_future<void> released = release.get_future().share();
    pool->start([released]() { released.wait(); });

    core.extensions().refreshSoon();
    // The refresh starts a quarter of a second after it is asked for; its worker then waits behind the held thread.
    constexpr qint64 kRefreshHasStartedMs = 600;
    QElapsedTimer pumped;
    pumped.start();
    while (pumped.elapsed() < kRefreshHasStartedMs)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }

    release.set_value();
    pool->waitForDone();
    pool->setMaxThreadCount(threads);
}

} // namespace

TEST(ApplicationTeardown, TheWindowTakesItsContextDownAndTheSessionShutsDownCleanly)
{
    ASSERT_EQ(an::ui::appContext(), nullptr);

    an::ui::ApplicationSession session;
    an::ui::shell::ApplicationCore core;
    an::ui::StartedApplication started = startShell(core, session);
    ASSERT_NE(started.shell, nullptr);
    QWidget* const window = started.shell->mainWindow();
    ASSERT_NE(window, nullptr);
    ASSERT_TRUE(session.isOpen());
    an::ui::IAppContext* const context = an::ui::appContext();
    ASSERT_NE(context, nullptr);
    ASSERT_EQ(context->getMainWindow(), window);

    // A view still open when the application closes - with nothing unsaved, so closing asks nothing: its document holds
    // an image of the session until the window closes its views.
    std::optional<an::ui::ImageDocument> document =
        an::tests::app::filledDocument(session.engineSession(), QStringLiteral("open when the application closes"));
    ASSERT_TRUE(document.has_value());
    const std::weak_ptr<const an::consumer::ImageAsset> image = document->asset();
    ImageViewControl* const view = context->getViewFactory()->createNewImageViewControlFromImage(
        nullptr, std::move(*document), nullptr, "", ViewControlMode::standard, nullptr, false, false);
    ASSERT_NE(view, nullptr);
    const QPointer<ImageViewControl> viewGuard(view);

    // The application's exit: the window is closed, which closes every view, and the event loop returns.
    ASSERT_TRUE(window->close());

    const an::Status shut = an::ui::stopApplication(std::move(started.shell), session);

    EXPECT_EQ(an::ui::appContext(), nullptr) << "the window left the context it installed behind it";
    EXPECT_TRUE(viewGuard.isNull());
    EXPECT_TRUE(image.expired()) << "the closed view's image is still held: " << image.use_count();
    EXPECT_TRUE(shut.ok()) << "the session did not shut down cleanly after the window went: " << shut.message();
    EXPECT_EQ(session.engineSession().state(), an::consumer::SessionState::Closed);
}

// The quarantine holds what the shell's own libraries free, not only what this executable frees: on Windows a library
// frees through its own import of the C runtime's free, which this executable's operator delete does not reach, so a
// window the shell freed was neither poisoned nor kept and a read of it after it went passed unseen. A core made and
// gone frees its state in the shell core's library.
TEST(ApplicationTeardown, TheQuarantineHoldsWhatTheShellsLibrariesFree)
{
#if !defined(_WIN32)
    GTEST_SKIP()
        << "elsewhere the libraries free through this executable's operator delete, which the quarantine holds";
#else
    if (!an::tests::viewer::kQuarantineHoldsFreedBlocks)
    {
        GTEST_SKIP() << "the quarantine holds nothing here";
    }
    const an::tests::viewer::FreedMemoryQuarantine quarantine;
    {
        const auto core = std::make_unique<an::ui::shell::ApplicationCore>();
    }
    EXPECT_GT(quarantine.heldFromLibraries(), 0u) << "nothing the shell core's library freed was held";
#endif
}

// Quitting with the Session Console open. The console is one of the window's children, which the window's base class
// deletes after the window's own state is gone, so nothing the console signals on its way out may reach that state.
// The window goes under a quarantine that poisons every block this executable frees and keeps it: a handler that read
// the window's state after it went faults, rather than reading what the freed state still held.
TEST(ApplicationTeardown, QuittingWithTheSessionConsoleOpenReadsNothingOfTheWindowAfterItsStateIsGone)
{
    ASSERT_EQ(an::ui::appContext(), nullptr);

    an::ui::ApplicationSession session;
    an::ui::shell::ApplicationCore core;
    an::ui::StartedApplication started = startShell(core, session);
    ASSERT_NE(started.shell, nullptr);
    QWidget* const window = started.shell->mainWindow();
    ASSERT_NE(window, nullptr);
    ASSERT_TRUE(session.isOpen());
    started.shell->setSessionConsoleVisible(true);
    ASSERT_TRUE(started.shell->isSessionConsoleVisible());
    // The console declares no meta-object of its own, so it is told by its type.
    const QList<QWidget*> children = window->findChildren<QWidget*>();
    ASSERT_TRUE(std::any_of(children.cbegin(), children.cend(), [](QWidget* child) {
        return dynamic_cast<LogViewerControl*>(child) != nullptr;
    })) << "the Session Console did not open among the window's children";

    ASSERT_TRUE(window->close());
    an::Status shut = an::Status::success();
    {
        const an::tests::viewer::FreedMemoryQuarantine quarantine;
        shut = an::ui::stopApplication(std::move(started.shell), session);
    }

    EXPECT_EQ(an::ui::appContext(), nullptr);
    EXPECT_TRUE(shut.ok()) << "the session did not shut down cleanly after the window went: " << shut.message();
}

// A read of the settings still waiting on the thread pool when the application closes - a process window's read of its
// frame rate waits there behind the frames it paces, holding the store it asks - reads the store while it is still
// there: the window lets the pool's work finish before its settings stores go. The read is held until the teardown has
// begun, and the window goes under the quarantine, so a read that reached a store already gone faults.
TEST(ApplicationTeardown, ASettingsReadStillWaitingOnThePoolWhenTheApplicationClosesFindsTheStore)
{
    ASSERT_EQ(an::ui::appContext(), nullptr);

    an::ui::ApplicationSession session;
    an::ui::shell::ApplicationCore core;
    an::ui::StartedApplication started = startShell(core, session);
    ASSERT_NE(started.shell, nullptr);
    QWidget* const window = started.shell->mainWindow();
    ASSERT_NE(window, nullptr);
    ASSERT_TRUE(session.isOpen());
    an::ui::IAppContext* const context = an::ui::appContext();
    ASSERT_NE(context, nullptr);
    an::ui::IGlobalSettingsProvider* const settings = context->getGlobalSettings();
    ASSERT_NE(settings, nullptr);
    const QString rate = QString::fromLatin1(SettingsKeys::PROCESSING_PREVIEW_FRAME_RATE);
    ASSERT_TRUE(settings->upsert(rate, QStringLiteral("12")));

    std::promise<void> release;
    std::shared_future<void> released = release.get_future().share();
    auto answered = std::make_shared<QString>();
    QThreadPool::globalInstance()->start([settings, released, answered, rate]() {
        released.wait();
        *answered = settings->select(rate, QStringLiteral("30"));
    });

    // The read is let go once the teardown has begun - the Session Console's drawer goes at the head of the window's
    // destructor, before the pool is drained and the stores close - rather than after a while.
    QObject* const drawer = window->findChild<QObject*>(QStringLiteral("observatoryConsoleDrawer"));
    ASSERT_NE(drawer, nullptr);
    bool releasedOnce = false;
    QObject::connect(drawer, &QObject::destroyed, [&release, &releasedOnce]() {
        if (!releasedOnce)
        {
            releasedOnce = true;
            release.set_value();
        }
    });
    ASSERT_TRUE(window->close());
    an::Status shut = an::Status::success();
    {
        const an::tests::viewer::FreedMemoryQuarantine quarantine;
        shut = an::ui::stopApplication(std::move(started.shell), session);
    }
    EXPECT_TRUE(releasedOnce) << "the teardown never reached the drawer";
    if (!releasedOnce)
    {
        release.set_value();
        QThreadPool::globalInstance()->waitForDone();
    }

    EXPECT_EQ(*answered, QStringLiteral("12")) << "the read did not find the store it asked";
    EXPECT_EQ(an::ui::appContext(), nullptr);
    EXPECT_TRUE(shut.ok()) << "the session did not shut down cleanly after the window went: " << shut.message();
}

// A discovery of the installed extensions that ends as the application closes. Its result is posted for the GUI thread
// and not yet delivered when the window is asked to close, and the shutdown delivers it once the window, and with it
// the settings stores, have gone. It registers nothing then: the background work was cancelled as the close was
// accepted. And the SDK the extensions' sessions talk to holds no store from the moment the stores close - it is the
// core's, and outlives them.
TEST(ApplicationTeardown, ADiscoveryThatEndsAsTheApplicationClosesRegistersNothingAndReadsNoStore)
{
    ASSERT_EQ(an::ui::appContext(), nullptr);

    an::ui::ApplicationSession session;
    an::ui::shell::ApplicationCore core;
    an::ui::StartedApplication started = startShell(core, session);
    ASSERT_NE(started.shell, nullptr);
    QWidget* const window = started.shell->mainWindow();
    ASSERT_NE(window, nullptr);
    an::ui::extensions::ExtensionSdkService& sdk = core.extensions().launchCoordinator().sdkService();
    ASSERT_TRUE(sdk.hasGlobalSettingsPersistence()) << "the SDK was not lent the settings store at the start";

    leaveARefreshedDiscoveryPosted(core);
    int menusChanged = 0;
    const std::size_t subscription = core.processMenus().subscribe(
        [&menusChanged](an::ui::shell::ProcessMenuModel::Change /*change*/) { ++menusChanged; });

    ASSERT_TRUE(window->close());
    an::Status shut = an::Status::success();
    EXPECT_NO_THROW(shut = an::ui::stopApplication(std::move(started.shell), session));
    // What is still posted is delivered here at the latest, with the stores closed.
    EXPECT_NO_THROW(QCoreApplication::sendPostedEvents());
    core.processMenus().unsubscribe(subscription);

    EXPECT_FALSE(sdk.hasGlobalSettingsPersistence()) << "the SDK kept the settings store after the stores closed";
    EXPECT_EQ(menusChanged, 0) << "a discovery delivered after the close was accepted registered its packages";
    EXPECT_EQ(an::ui::appContext(), nullptr);
    EXPECT_TRUE(shut.ok()) << "the session did not shut down cleanly after the window went: " << shut.message();
}

// The same discovery in an application that goes on running registers what it found: the case above holds something
// only while a refreshed discovery does land this way.
TEST(ApplicationTeardown, ADiscoveryThatEndsWhileTheApplicationRunsRegistersItsPackages)
{
    ASSERT_EQ(an::ui::appContext(), nullptr);

    an::ui::ApplicationSession session;
    an::ui::shell::ApplicationCore core;
    an::ui::StartedApplication started = startShell(core, session);
    ASSERT_NE(started.shell, nullptr);
    QWidget* const window = started.shell->mainWindow();
    ASSERT_NE(window, nullptr);

    leaveARefreshedDiscoveryPosted(core);
    int menusChanged = 0;
    const std::size_t subscription = core.processMenus().subscribe(
        [&menusChanged](an::ui::shell::ProcessMenuModel::Change /*change*/) { ++menusChanged; });
    QCoreApplication::sendPostedEvents();
    core.processMenus().unsubscribe(subscription);
    EXPECT_GT(menusChanged, 0) << "the refreshed discovery registered nothing while the application ran";

    ASSERT_TRUE(window->close());
    const an::Status shut = an::ui::stopApplication(std::move(started.shell), session);
    EXPECT_TRUE(shut.ok()) << shut.message();
}
