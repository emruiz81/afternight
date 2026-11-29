// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include <gtest/gtest.h>

#include <QCloseEvent>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QMainWindow>
#include <QMessageBox>
#include <QPushButton>
#include <QSize>
#include <QStringList>

#include "app/AppLifecycleCoordinator.h"
#include "controls/ImageViewControlManager.h"
#include "fixtures/WindowDriving.h"

#include <memory>

TEST(AfterNightAppWindowGeometrySuite, MainWindowMinimumSizeTargets720pLayouts)
{
    EXPECT_EQ(an::ui::kMainWindowMinimumWidth, 1200);
    EXPECT_EQ(an::ui::kMainWindowMinimumHeight, 720);
}

TEST(AfterNightAppLifecycleCloseSuite, PrepareForCloseStopsOpenProcessesAfterConfirmation)
{
    ImageViewControlManager image_view_control_manager;
    QMainWindow main_window;
    bool close_open_processes_called = false;
    int prompt_count = 0;

    an::ui::AppLifecycleCoordinator::Dependencies dependencies;
    dependencies.mainWindow = &main_window;
    dependencies.imageViewControlManager = &image_view_control_manager;
    dependencies.getNumOfOpenProcesses = []() { return static_cast<size_t>(2); };
    dependencies.closeOpenProcesses = [&close_open_processes_called]() { close_open_processes_called = true; };
    dependencies.messageBoxYesNo = [&prompt_count](QWidget*, const QString&, const QString&, bool, int* ret) {
        ++prompt_count;
        if (ret)
        {
            *ret = QMessageBox::Yes;
        }
    };

    an::ui::AppLifecycleCoordinator coordinator(dependencies);

    EXPECT_TRUE(coordinator.prepareForClose());
    EXPECT_EQ(prompt_count, 1);
    EXPECT_TRUE(close_open_processes_called);
}

TEST(AfterNightAppLifecycleCloseSuite, PrepareForCloseCancelsBackgroundWorkAfterCloseIsAccepted)
{
    ImageViewControlManager image_view_control_manager;
    QMainWindow main_window;
    bool cancel_background_work_called = false;

    an::ui::AppLifecycleCoordinator::Dependencies dependencies;
    dependencies.mainWindow = &main_window;
    dependencies.imageViewControlManager = &image_view_control_manager;
    dependencies.cancelBackgroundWork = [&cancel_background_work_called]() { cancel_background_work_called = true; };

    an::ui::AppLifecycleCoordinator coordinator(dependencies);

    EXPECT_TRUE(coordinator.prepareForClose());
    EXPECT_TRUE(cancel_background_work_called);
}

TEST(AfterNightAppLifecycleCloseSuite, PrepareForCloseLeavesOpenProcessesRunningWhenUserCancels)
{
    ImageViewControlManager image_view_control_manager;
    QMainWindow main_window;
    bool cancel_background_work_called = false;
    bool close_open_processes_called = false;
    int prompt_count = 0;

    an::ui::AppLifecycleCoordinator::Dependencies dependencies;
    dependencies.mainWindow = &main_window;
    dependencies.imageViewControlManager = &image_view_control_manager;
    dependencies.cancelBackgroundWork = [&cancel_background_work_called]() { cancel_background_work_called = true; };
    dependencies.getNumOfOpenProcesses = []() { return static_cast<size_t>(1); };
    dependencies.closeOpenProcesses = [&close_open_processes_called]() { close_open_processes_called = true; };
    dependencies.messageBoxYesNo = [&prompt_count](QWidget*, const QString&, const QString&, bool, int* ret) {
        ++prompt_count;
        if (ret)
        {
            *ret = QMessageBox::No;
        }
    };

    an::ui::AppLifecycleCoordinator coordinator(dependencies);

    EXPECT_FALSE(coordinator.prepareForClose());
    EXPECT_EQ(prompt_count, 1);
    EXPECT_FALSE(cancel_background_work_called);
    EXPECT_FALSE(close_open_processes_called);
}

namespace
{

/// A main window that asks the coordinator before it closes, as a shell's does.
class ClosingWindow final : public QMainWindow
{
public:
    const an::ui::AppLifecycleCoordinator* coordinator = nullptr;
    bool closed = false;

protected:
    void closeEvent(QCloseEvent* event) override
    {
        if (coordinator != nullptr && !coordinator->prepareForClose())
        {
            event->ignore();
            return;
        }
        closed = true;
        QMainWindow::closeEvent(event);
    }
};

/// What a close over runs was asked, answered and did.
struct CloseOverRuns
{
    QStringList running;
    QStringList questions;
    int answer = QMessageBox::Yes;
    int stops = 0;
    bool stopEndsTheRuns = false;
    bool processesClosed = false;

    [[nodiscard]] an::ui::AppLifecycleCoordinator::Dependencies dependencies(QMainWindow& window,
                                                                             ImageViewControlManager& views)
    {
        an::ui::AppLifecycleCoordinator::Dependencies made;
        made.mainWindow = &window;
        made.imageViewControlManager = &views;
        made.getNumOfOpenProcesses = []() { return static_cast<size_t>(1); };
        made.closeOpenProcesses = [this]() { processesClosed = true; };
        made.runningTasks = [this]() { return running; };
        made.stopRunningTasks = [this]() {
            ++stops;
            if (stopEndsTheRuns)
            {
                running.clear();
            }
        };
        made.messageBoxYesNo = [this](QWidget*, const QString&, const QString& text, bool, int* ret) {
            questions.append(text);
            if (ret != nullptr)
            {
                *ret = answer;
            }
        };
        return made;
    }
};

/// The message a close shows while it waits for runs; null when it shows none.
[[nodiscard]] QMessageBox* waitingMessage(const QMainWindow& window)
{
    auto* const box = window.findChild<QMessageBox*>(QString::fromLatin1(an::ui::kCloseWaitsForRunsName));
    return box != nullptr && box->isVisible() ? box : nullptr;
}

} // namespace

// A close over a run on its way asks about the run by its task's name - one question, in the place of the one about
// the processes still open - and, agreed to, asks the run to stop and waits for it where the person sees it: the
// window is not closed over the run. Asked for again meanwhile it still waits; once the run has stopped the window
// closes, and nothing is asked a second time.
TEST(AfterNightAppLifecycleCloseSuite, ACloseOverARunNamesItStopsItAndClosesOnceItHasStopped)
{
    ImageViewControlManager views;
    ClosingWindow window;
    CloseOverRuns close;
    close.running = {QStringLiteral("Crop")};
    const an::ui::AppLifecycleCoordinator coordinator(close.dependencies(window, views));
    window.coordinator = &coordinator;
    window.show();

    EXPECT_FALSE(window.close());
    ASSERT_EQ(close.questions.size(), 1);
    EXPECT_TRUE(close.questions.front().contains(QStringLiteral("Crop is still running")))
        << close.questions.front().toStdString();
    EXPECT_EQ(close.stops, 1);
    EXPECT_FALSE(window.closed) << "the window closed over a run on its way";
    EXPECT_FALSE(close.processesClosed);
    QMessageBox* const waiting = waitingMessage(window);
    ASSERT_NE(waiting, nullptr) << "the close waits where nobody sees it";
    EXPECT_EQ(waiting->windowModality(), Qt::ApplicationModal);
    EXPECT_TRUE(waiting->text().contains(QStringLiteral("Crop")));

    // Asked for again while it waits: it still waits, and asks nothing.
    EXPECT_FALSE(window.close());
    EXPECT_EQ(close.questions.size(), 1);
    EXPECT_EQ(close.stops, 1);

    // The run stops.
    close.running.clear();
    EXPECT_TRUE(an::tests::app::processEventsUntil([&window]() { return window.closed; }, 3000))
        << "the window did not close once the run had stopped";
    EXPECT_EQ(close.questions.size(), 1) << "the close asked again once the run had stopped";
    EXPECT_TRUE(close.processesClosed);
    EXPECT_EQ(waitingMessage(window), nullptr);
}

// Several runs are named together, and a close the person declines stops none of them.
TEST(AfterNightAppLifecycleCloseSuite, ACloseOverRunsThatIsDeclinedStopsNothing)
{
    ImageViewControlManager views;
    ClosingWindow window;
    CloseOverRuns close;
    close.running = {QStringLiteral("Crop"), QStringLiteral("Rotate"), QStringLiteral("StarNet")};
    close.answer = QMessageBox::No;
    const an::ui::AppLifecycleCoordinator coordinator(close.dependencies(window, views));
    window.coordinator = &coordinator;
    window.show();

    EXPECT_FALSE(window.close());
    ASSERT_EQ(close.questions.size(), 1);
    EXPECT_TRUE(close.questions.front().contains(QStringLiteral("Crop, Rotate and StarNet are still running")))
        << close.questions.front().toStdString();
    EXPECT_EQ(close.stops, 0);
    EXPECT_EQ(waitingMessage(window), nullptr);
    EXPECT_FALSE(window.closed);
}

// The message a close waits under offers to keep the application open: taken, the close is given up - the window
// stays when the runs have stopped - and a later close is a close like any other.
TEST(AfterNightAppLifecycleCloseSuite, ACloseThatWaitsForRunsIsGivenUpByKeepingTheApplicationOpen)
{
    ImageViewControlManager views;
    ClosingWindow window;
    CloseOverRuns close;
    close.running = {QStringLiteral("Crop")};
    const an::ui::AppLifecycleCoordinator coordinator(close.dependencies(window, views));
    window.coordinator = &coordinator;
    window.show();

    EXPECT_FALSE(window.close());
    QMessageBox* const waiting = waitingMessage(window);
    ASSERT_NE(waiting, nullptr);
    auto* const keep = waiting->findChild<QPushButton*>(QString::fromLatin1(an::ui::kCloseWaitsForRunsKeepOpenName));
    ASSERT_NE(keep, nullptr);
    keep->click();
    EXPECT_TRUE(an::tests::app::processEventsUntil([&window]() { return waitingMessage(window) == nullptr; }, 3000));

    close.running.clear();
    EXPECT_FALSE(an::tests::app::processEventsUntil([&window]() { return window.closed; }, 300))
        << "a close that was given up closed the window";

    // A later close asks what a close with nothing running asks, and closes.
    EXPECT_TRUE(window.close());
    EXPECT_EQ(close.questions.size(), 2);
    EXPECT_TRUE(window.closed);
}

// Runs that have stopped by the time they were asked to leave nothing to wait for: the window closes at once.
TEST(AfterNightAppLifecycleCloseSuite, ACloseOverRunsThatStopAtOnceWaitsForNothing)
{
    ImageViewControlManager views;
    ClosingWindow window;
    CloseOverRuns close;
    close.running = {QStringLiteral("Crop")};
    close.stopEndsTheRuns = true;
    const an::ui::AppLifecycleCoordinator coordinator(close.dependencies(window, views));
    window.coordinator = &coordinator;
    window.show();

    EXPECT_TRUE(window.close());
    EXPECT_EQ(close.questions.size(), 1);
    EXPECT_EQ(close.stops, 1);
    EXPECT_TRUE(window.closed);
    EXPECT_TRUE(close.processesClosed);
}

// ---- The polls of a case end with it

namespace
{

/// The generation of the case that left a poll running; none until that case has run.
int g_generationOfTheCaseThatLeftAPoll = -1;

} // namespace

// A case that answers every message box and ends without ending its poll, as a case whose fixture is not the window's
// own does: the next case must not be answered by it.
TEST(CasePolls, ACaseLeavesItsAnswererRunning)
{
    g_generationOfTheCaseThatLeftAPoll = an::tests::app::g_caseGeneration;
    an::tests::app::answerEveryMessageBox(std::make_shared<an::tests::app::Answered>());
    QCoreApplication::processEvents();
}

// The poll the case before left running answers nothing here: the suite ended it as that case ended. Left running, it
// pressed a later case's buttons - the waiting close's Keep AfterNight Open among them.
TEST(CasePolls, TheNextCaseIsNotAnsweredByIt)
{
    if (g_generationOfTheCaseThatLeftAPoll < 0)
    {
        GTEST_SKIP() << "holds what the case before it left";
    }
    EXPECT_GT(an::tests::app::g_caseGeneration, g_generationOfTheCaseThatLeftAPoll)
        << "the case before ended and its polls did not";
    QMessageBox box(QMessageBox::Information, QStringLiteral("Unanswered"),
                    QStringLiteral("No poll of an ended case answers this."), QMessageBox::Ok);
    box.show();
    QElapsedTimer waited;
    waited.start();
    while (waited.elapsed() < 200)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    EXPECT_TRUE(box.isVisible()) << "a poll of the case before answered this case's box";
}
