// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// A run of Image Integration in the Observatory window, as a person meets it: the run is shown in the task's page and
/// no window opens over the application; the task says the job it holds; its rail item carries the run's arc - how far
/// the whole run has come - and its tooltip the step the run is at; leaving the page leaves the run running, and
/// coming back shows it where it is; and a run that ends while another place is shown is said in the window's
/// transient message, which offers the way to it. A run that starts with no project open is given one in its output
/// folder when the settings ask for it - made there, or the one that was there, opened - the job is listed with it
/// and what the run made are its images. The runs are the suite's fixture pipeline's, which a case lets go on one
/// report at a time.

#include "ObservatoryWindowCase.h"

#include "Test_ImageIntegration/workflow/FixturePipeline.h"

#include "pages/IntegrationHubPage.h"
#include "pages/TaskPage.h"
#include "tasks/TaskPresenter.h"
#include "workspaces/WorkspaceHost.h"

#include "components/AnIconRail.h"
#include "components/AnSnackbar.h"
#include "components/AnStageList.h"
#include "components/AnTaskHeader.h"
#include "components/RailItem.h"
#include "controls/TopLevelProcessBaseControl.h"
#include "controls/settings/SettingsKeys.h"
#include "core/ApplicationCore.h"
#include "processes/ImageIntegration/ImageIntegrationProcess.h"
#include "processes/ImageIntegration/model/IntegrationDataModel.h"
#include "processes/ImageIntegration/persistence/IntegrationDatabase.h"
#include "processes/ImageIntegration/ui_models/IntegrationJobsModel.h"
#include "processes/ImageIntegration/widgets/WorkflowRunView.h"
#include "processes/ImageIntegration/workflow/WorkflowRunStanding.h"
#include "projects/ProjectService.h"
#include "services/ProcessLaunchService.h"
#include "tasks/TaskModel.h"

#include <QAbstractButton>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include <memory>

namespace an::tests::observatory
{
namespace
{

using an::tests::integration::fixtureManifest;
using an::tests::integration::fixtureManifestWithAStack;
using an::tests::integration::fixturePipeline;
using an::tests::integration::fixturePipelineWithAStack;
using an::tests::integration::RunGate;
using an::ui::observatory::IntegrationHubPage;
using an::ui::shell::Task;
using an::ui::shell::TaskId;

constexpr int kWaitMs = 20000;

void settle()
{
    for (int round = 0; round < 3; ++round)
    {
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QCoreApplication::processEvents();
    }
}

/// The cases of a run of Image Integration as a task: each launches it as its menu entry does, on the session it keeps
/// outside any project, emptied before and after, and runs the fixture pipeline from it.
class IntegrationTask : public ObservatoryWindowCase
{
protected:
    void SetUp() override
    {
        ObservatoryWindowCase::SetUp();
        forgetTheSession();
        // A job is given no project unless a case asks for one: the cases of a run are about the run.
        jobsGetAProject(false);
    }

    void TearDown() override
    {
        // A run still on its way goes to its end before its page closes.
        if (m_gate)
        {
            m_gate->open();
        }
        if (!m_process.isNull())
        {
            (void)an::tests::app::processEventsUntil([this]() { return !m_process->runState().running(); }, kWaitMs);
        }
        ObservatoryWindowCase::TearDown();
        settle();
        // A project a job was given is closed, and forgotten among the ones used last.
        (void)core().projects().close();
        an::ui::IGlobalSettingsProvider* const settings = core().globalSettings();
        (void)settings->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_RECENT), QString());
        (void)settings->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_LAST), QString());
        core().projects().setSettings(settings);
        jobsGetAProject(true);
        settle();
        forgetTheSession();
        window().integrationJobs().refresh();
        (void)an::tests::app::processEventsUntil([]() { return !window().integrationJobs().isReading(); }, kWaitMs);
    }

    static void forgetTheSession()
    {
        IntegrationDatabase database(ImageIntegration::applicationSessionDatabasePath());
        if (database.initialize())
        {
            (void)database.deleteSession(QStringLiteral("last_session"));
        }
    }

    [[nodiscard]] static an::ui::observatory::TaskPresenter& tasks()
    {
        return *window().taskPresenter();
    }

    /// Saves the session a launched Image Integration opens on, as a job of no frame: the hub lists it.
    void saveTheSession()
    {
        IntegrationDataModel model;
        model.setOutputDirectory(m_output.path());
        IntegrationDatabase store(ImageIntegration::applicationSessionDatabasePath());
        EXPECT_TRUE(store.saveSession(QStringLiteral("last_session"), model.toJson()))
            << store.lastError().toStdString();
    }

    /// Whether the settings ask for a project in the output folder of a job that runs with none open.
    static void jobsGetAProject(const bool asked)
    {
        (void)core().globalSettings()->upsert(QString::fromLatin1(SettingsKeys::PROJECTS_CREATE_FOR_INTEGRATION_JOBS),
                                              asked ? QStringLiteral("1") : QStringLiteral("0"));
    }

    /// Launches Image Integration as its menu entry does, on a job that writes to the case's output folder.
    ImageIntegrationProcess* launchOnTheOutputFolder()
    {
        EXPECT_TRUE(core().processLaunch().launch(IntegrationHubPage::kImageIntegration));
        settle();
        for (TopLevelProcessBaseControl* process : core().openProcesses().snapshot())
        {
            if (auto* const integration = dynamic_cast<ImageIntegrationProcess*>(process))
            {
                m_process = integration;
            }
        }
        if (m_process.isNull())
        {
            ADD_FAILURE() << "Image Integration did not open";
            return nullptr;
        }
        EXPECT_TRUE(m_output.isValid());
        m_process->model()->setOutputDirectory(output());
        settle();
        return m_process.data();
    }

    /// Starts the fixture pipeline with a stack from the process, into the case's output folder.
    bool runWithAStack()
    {
        m_gate = std::make_shared<RunGate>();
        const bool started =
            m_process->startRun(fixtureManifestWithAStack(output()), fixturePipelineWithAStack(m_gate));
        settle();
        return started;
    }

    [[nodiscard]] QString output() const
    {
        return QDir::cleanPath(m_output.path());
    }

    /// Launches Image Integration as its menu entry does and starts the fixture pipeline from it.
    ImageIntegrationProcess* launchAndRun()
    {
        EXPECT_TRUE(core().processLaunch().launch(IntegrationHubPage::kImageIntegration));
        settle();
        for (TopLevelProcessBaseControl* process : core().openProcesses().snapshot())
        {
            if (auto* const integration = dynamic_cast<ImageIntegrationProcess*>(process))
            {
                m_process = integration;
            }
        }
        if (m_process.isNull())
        {
            ADD_FAILURE() << "Image Integration did not open";
            return nullptr;
        }
        m_gate = std::make_shared<RunGate>();
        EXPECT_TRUE(m_output.isValid());
        EXPECT_TRUE(m_process->startRun(fixtureManifest(m_output.path()), fixturePipeline(m_gate)));
        settle();
        return m_process.data();
    }

    [[nodiscard]] TaskId taskId() const
    {
        const Task* const task = tasks().model().taskFor(m_process.data());
        return task != nullptr ? task->id : 0u;
    }

    [[nodiscard]] an::ui::RailItem railItem() const
    {
        const QString id = Window::railTaskId(taskId());
        for (const an::ui::RailItem& item : window().rail()->items())
        {
            if (item.id == id)
            {
                return item;
            }
        }
        return an::ui::RailItem{};
    }

    /// Waits for the run to reach a step of its stages; whether it did.
    [[nodiscard]] bool reaches(const int step) const
    {
        return an::tests::app::processEventsUntil(
            [this, step]() { return m_process->runView() != nullptr && m_process->runView()->standing().step == step; },
            kWaitMs);
    }

    [[nodiscard]] bool ends() const
    {
        return an::tests::app::processEventsUntil([this]() { return !m_process->runState().running(); }, kWaitMs);
    }

    using Window = an::ui::observatory::ObservatoryWindow;

    QTemporaryDir m_output;
    std::shared_ptr<RunGate> m_gate;
    QPointer<ImageIntegrationProcess> m_process;
};

} // namespace

// Image Integration keeps one job at a time and autosaves it: a launch while one is open - the hub's New integration,
// its menu entry, the palette - shows the one that is open, in front, rather than making another over the same job,
// whose autosave would replace the first one's work and whose run would share its folder.
TEST_F(IntegrationTask, ALaunchWhileImageIntegrationIsOpenShowsTheOneThatIsOpen)
{
    ImageIntegrationProcess* const first = launchOnTheOutputFolder();
    ASSERT_NE(first, nullptr);
    const TaskId firstTask = taskId();
    window().showHome();
    settle();
    ASSERT_FALSE(window().isTaskPageShown());

    for (int launch = 0; launch < 2; ++launch)
    {
        EXPECT_TRUE(core().processLaunch().launch(IntegrationHubPage::kImageIntegration));
        settle();
    }
    int open = 0;
    for (TopLevelProcessBaseControl* process : core().openProcesses().snapshot())
    {
        open += dynamic_cast<ImageIntegrationProcess*>(process) != nullptr ? 1 : 0;
    }
    EXPECT_EQ(open, 1) << "a launch made another Image Integration over the one that was open";
    EXPECT_TRUE(window().isTaskPageShown()) << "the Image Integration that is open was not shown";
    const Task* const shown = tasks().model().taskFor(first);
    ASSERT_NE(shown, nullptr);
    EXPECT_EQ(shown->id, firstTask);
    EXPECT_EQ(tasks().model().current(), firstTask);
}

// The run is shown in the task's page - no window opens over the application - and the task's rail item follows it:
// the arc is how far the whole run has come, and the tooltip says the process, the job and the step the run is at.
TEST_F(IntegrationTask, RailFollowsTheRun)
{
    ImageIntegrationProcess* const process = launchAndRun();
    ASSERT_NE(process, nullptr);
    ASSERT_TRUE(window().isTaskPageShown());
    ASSERT_EQ(window().shownTask(), taskId());
    WorkflowRunView* const view = process->runView();
    ASSERT_NE(view, nullptr);
    EXPECT_TRUE(window().taskPage(taskId())->isAncestorOf(view));
    EXPECT_TRUE(view->isVisible());
    EXPECT_EQ(QApplication::activeModalWidget(), nullptr) << "no window stands over the application";

    // The task is named by its job.
    const Task* const task = tasks().model().taskFor(process);
    ASSERT_NE(task, nullptr);
    EXPECT_EQ(task->targetName, process->sessionName());
    EXPECT_EQ(railItem().text, QStringLiteral("Image Integration - last_session"));
    EXPECT_EQ(railItem().runPhase, an::ui::RailRunPhase::Running);

    m_gate->allow(1);
    ASSERT_TRUE(reaches(1));
    settle();
    ASSERT_TRUE(railItem().progress.has_value());
    EXPECT_EQ(*railItem().progress, 25) << "half of the first of two stages";
    EXPECT_EQ(window().rail()->itemToolTip(Window::railTaskId(taskId())),
              QStringLiteral("Image Integration - last_session - Step 1/2: Bias 25 %"));

    m_gate->allow(2);
    ASSERT_TRUE(reaches(2));
    settle();
    EXPECT_EQ(*railItem().progress, 63);
    EXPECT_EQ(window().rail()->itemToolTip(Window::railTaskId(taskId())),
              QStringLiteral("Image Integration - last_session - Step 2/2: Registration 63 %"));
    // The task's header says the same, and its bar is the run's.
    const an::ui::AnTaskHeader* const header = window().taskPage(taskId())->header();
    EXPECT_EQ(header->state(), an::ui::AnTaskHeader::State::Running);

    m_gate->open();
    ASSERT_TRUE(ends());
    settle();
    EXPECT_EQ(process->runState().phase, an::ui::ProcessRunState::Phase::Succeeded);
    EXPECT_NE(railItem().runPhase, an::ui::RailRunPhase::Running);
    EXPECT_FALSE(railItem().progress.has_value());
    EXPECT_TRUE(view->isFinished());
}

// Leaving the page leaves the run running: on another place the run goes on and the rail still follows it; coming back
// to the task shows the run where it is.
TEST_F(IntegrationTask, RunContinuesWhenThePageIsLeft)
{
    saveTheSession();
    ImageIntegrationProcess* const process = launchAndRun();
    ASSERT_NE(process, nullptr);
    const TaskId id = taskId();
    m_gate->allow(1);
    ASSERT_TRUE(reaches(1));

    window().showIntegrationHub();
    settle();
    ASSERT_TRUE(window().isIntegrationHubShown());
    ASSERT_FALSE(window().isTaskPageShown());
    EXPECT_TRUE(process->runState().running()) << "the run is not the page's to stop";

    // It goes on while another place is shown.
    m_gate->allow(2);
    ASSERT_TRUE(reaches(2));
    settle();
    EXPECT_TRUE(window().isIntegrationHubShown()) << "a run that moves on takes the person nowhere";
    EXPECT_EQ(process->runState().text, QStringLiteral("Step 2/2: Registration"));
    EXPECT_EQ(*railItem().progress, 63);

    // The hub's row of the job says the same.
    window().integrationJobs().refresh();
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        []() {
            for (const ImageIntegration::IntegrationJob& job : window().integrationJobs().jobs())
            {
                if (job.status == ImageIntegration::IntegrationJobStatus::Running)
                {
                    return ImageIntegration::integrationJobStatusText(job).contains(
                        QStringLiteral("Step 2/2: Registration"));
                }
            }
            return false;
        },
        kWaitMs));

    // Coming back shows the run where it is.
    ASSERT_TRUE(tasks().show(id));
    settle();
    ASSERT_TRUE(window().isTaskPageShown());
    WorkflowRunView* const view = process->runView();
    ASSERT_NE(view, nullptr);
    EXPECT_TRUE(view->isVisible());
    EXPECT_FALSE(view->isFinished());
    EXPECT_EQ(view->standing().step, 2);
    const std::vector<an::ui::StageRow> rows = view->stageRows();
    ASSERT_EQ(rows.size(), 2u);
    EXPECT_EQ(rows[0].status, an::ui::StageStatus::Done);
    EXPECT_EQ(rows[1].status, an::ui::StageStatus::Running);

    m_gate->open();
    ASSERT_TRUE(ends());
    settle();
    EXPECT_TRUE(view->isFinished());
    EXPECT_FALSE(window().snackbar()->isVisible()) << "a run that ends in front of the person needs no message";
}

// A run that ends while another place is shown is said in the window's transient message, with the job's name and
// the way to the task; the page then shows how the run ended.
TEST_F(IntegrationTask, TheEndOfARunIsSaidWhereAnotherPlaceIsShown)
{
    ImageIntegrationProcess* const process = launchAndRun();
    ASSERT_NE(process, nullptr);
    const TaskId id = taskId();
    m_gate->allow(1);
    ASSERT_TRUE(reaches(1));
    window().showIntegrationHub();
    settle();
    ASSERT_TRUE(window().isIntegrationHubShown());

    m_gate->open();
    ASSERT_TRUE(ends());
    settle();
    an::ui::AnSnackbar* const snackbar = window().snackbar();
    ASSERT_TRUE(snackbar->isVisible());
    EXPECT_EQ(snackbar->text(), QStringLiteral("Image Integration finished"));
    EXPECT_EQ(snackbar->detail(), QStringLiteral("last_session"));
    EXPECT_EQ(snackbar->actionText(), QStringLiteral("Show"));
    EXPECT_TRUE(window().isIntegrationHubShown()) << "the end of a run takes the person nowhere";

    QAbstractButton* const show = snackbar->actionButton();
    ASSERT_NE(show, nullptr);
    show->click();
    settle();
    EXPECT_TRUE(window().isTaskPageShown());
    EXPECT_EQ(window().shownTask(), id);
    ASSERT_NE(process->runView(), nullptr);
    EXPECT_TRUE(process->runView()->isVisible());
    EXPECT_TRUE(process->runView()->wasSuccessful());
}

// What a run wrote opens in a workspace and the person stays on the run's page, its end and its buttons in view - no
// window stands over it - and the window's transient message says where the image is, its Show going there.
TEST_F(IntegrationTask, WhatARunWroteOpensInAWorkspaceAndThePageStays)
{
    ImageIntegrationProcess* const process = launchOnTheOutputFolder();
    ASSERT_NE(process, nullptr);
    const TaskId id = taskId();
    ASSERT_TRUE(runWithAStack());
    m_gate->open();
    ASSERT_TRUE(ends());

    const QString stacked = QDir(output()).filePath(QString::fromLatin1(an::tests::integration::kFixtureStackedFile));
    ImageViewControl* made = nullptr;
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [&made, &stacked]() {
            for (ImageViewControl* view : core().viewService().getListOfViewControls())
            {
                if (QFileInfo(view->document().names().sourcePath) == QFileInfo(stacked))
                {
                    made = view;
                    return true;
                }
            }
            return false;
        },
        kWaitMs))
        << "the run's stacked image did not open";
    settle();
    EXPECT_TRUE(window().isTaskPageShown()) << "what the run wrote took the person off its page";
    EXPECT_EQ(window().shownTask(), id);
    WorkflowRunView* const view = process->runView();
    ASSERT_NE(view, nullptr);
    EXPECT_TRUE(view->isVisible()) << "the run's view, with its end and its buttons, is out of sight";
    EXPECT_TRUE(view->wasSuccessful());
    EXPECT_EQ(QApplication::activeModalWidget(), nullptr) << "a window stands over the page";
    EXPECT_FALSE(window().workspaces().workspaceOf(*made).isEmpty()) << "the image is in no workspace";

    an::ui::AnSnackbar* const snackbar = window().snackbar();
    ASSERT_TRUE(snackbar->isVisible());
    EXPECT_TRUE(snackbar->text().startsWith(QStringLiteral("stacked_fixture opened in ")))
        << snackbar->text().toStdString();
    EXPECT_EQ(snackbar->actionText(), QStringLiteral("Show"));
    snackbar->actionButton()->click();
    settle();
    EXPECT_TRUE(window().isWorkspaceShown());
    EXPECT_EQ(core().viewService().getActiveImageViewControl(), made);
}

// A run stopped from the page ends as stopped, and the task can be closed again.
TEST_F(IntegrationTask, ARunStoppedFromThePageEndsAndTheTaskCloses)
{
    ImageIntegrationProcess* const process = launchAndRun();
    ASSERT_NE(process, nullptr);
    const TaskId id = taskId();
    m_gate->allow(1);
    ASSERT_TRUE(reaches(1));
    EXPECT_FALSE(tasks().canClose(id)) << "a task is not closed under its run";

    auto* const cancel = process->runView()->findChild<QPushButton*>(QStringLiteral("btnCancel"));
    ASSERT_NE(cancel, nullptr);
    cancel->click();
    ASSERT_TRUE(ends());
    settle();
    EXPECT_EQ(process->runState().phase, an::ui::ProcessRunState::Phase::Cancelled);
    EXPECT_TRUE(process->runView()->wasCancelled());
    EXPECT_TRUE(tasks().canClose(id));
}

// A run that starts with no project open is given one in its output folder: the folder is the project, named as
// it, stating that an integration job made it; the window says so and shows it in its top bar; the job is the
// project's, listed with it; the person stays on the task; and what the run made are the project's images.
TEST_F(IntegrationTask, ARunWithNoProjectOpenIsGivenOneInItsOutputFolder)
{
    jobsGetAProject(true);
    ImageIntegrationProcess* const process = launchOnTheOutputFolder();
    ASSERT_NE(process, nullptr);
    an::ui::shell::ProjectService& projects = core().projects();
    ASSERT_FALSE(projects.isOpen());

    ASSERT_TRUE(runWithAStack());
    ASSERT_TRUE(projects.isOpen()) << "the run was given no project";
    EXPECT_EQ(QDir::cleanPath(projects.currentFolder()), output());
    EXPECT_EQ(projects.current()->name, QDir(output()).dirName());
    EXPECT_EQ(projects.current()->origin, an::ui::shell::ProjectOrigin::IntegrationJob);
    EXPECT_TRUE(window().isTaskPageShown()) << "a project made for a job takes the person nowhere";
    EXPECT_EQ(window().shownTask(), taskId());
    an::ui::AnSnackbar* const snackbar = window().snackbar();
    EXPECT_TRUE(snackbar->isVisible());
    EXPECT_TRUE(snackbar->text().contains(projects.current()->name)) << snackbar->text().toStdString();
    EXPECT_EQ(snackbar->actionText(), QStringLiteral("Settings..."));

    // The job is the project's: its session is in the project's database, and the project records it.
    const QString database = QDir(output()).filePath(QStringLiteral("integration/") +
                                                     QString::fromLatin1(ImageIntegration::kSessionDatabaseFileName));
    EXPECT_TRUE(ImageIntegration::sameSessionDatabase(process->sessionDatabasePath(), database))
        << process->sessionDatabasePath().toStdString();
    ASSERT_EQ(projects.current()->integrations.size(), 1u);
    EXPECT_EQ(projects.current()->integrations.front().name, process->sessionName());
    window().integrationJobs().refresh();
    ASSERT_TRUE(an::tests::app::processEventsUntil(
        [process]() {
            for (const ImageIntegration::IntegrationJob& job : window().integrationJobs().jobs())
            {
                if (job.name == process->sessionName() && job.project == core().projects().current()->name)
                {
                    return true;
                }
            }
            return false;
        },
        kWaitMs))
        << "the job is not listed with its project";

    // What the run made are the project's images.
    m_gate->open();
    ASSERT_TRUE(ends());
    settle();
    ASSERT_TRUE(process->runView() != nullptr && process->runView()->wasSuccessful());
    const QString stacked = QDir(output()).filePath(QString::fromLatin1(an::tests::integration::kFixtureStackedFile));
    ASSERT_TRUE(QFileInfo(stacked).isFile());
    EXPECT_NE(projects.imageFor(stacked), nullptr) << "the stacked image is not the project's";
}

// A folder gets one project: a run into a folder that is a project already opens that project, and makes no other.
TEST_F(IntegrationTask, ARunIntoAFolderThatIsAProjectUsesIt)
{
    an::ui::shell::ProjectService& projects = core().projects();
    an::ui::shell::ProjectCreateRequest request;
    request.name = QStringLiteral("There Already");
    request.origin = an::ui::shell::ProjectOrigin::IntegrationJob;
    ASSERT_TRUE(projects.createInFolder(QDir::cleanPath(m_output.path()), request).ok());
    const QString id = projects.current()->id;
    ASSERT_TRUE(projects.close());
    settle();

    jobsGetAProject(true);
    ImageIntegrationProcess* const process = launchOnTheOutputFolder();
    ASSERT_NE(process, nullptr);
    ASSERT_TRUE(runWithAStack());
    ASSERT_TRUE(projects.isOpen());
    EXPECT_EQ(projects.current()->id, id) << "another project was made of the folder";
    EXPECT_EQ(projects.current()->name, QStringLiteral("There Already"));
    m_gate->open();
    ASSERT_TRUE(ends());
}

// With the setting off a run is given no project: it runs outside any, as it always has.
TEST_F(IntegrationTask, WithTheSettingOffARunIsGivenNoProject)
{
    jobsGetAProject(false);
    ImageIntegrationProcess* const process = launchOnTheOutputFolder();
    ASSERT_NE(process, nullptr);
    ASSERT_TRUE(runWithAStack());
    EXPECT_FALSE(core().projects().isOpen());
    EXPECT_FALSE(an::ui::shell::ProjectService::isProjectFolder(output()));
    EXPECT_TRUE(ImageIntegration::sameSessionDatabase(process->sessionDatabasePath(),
                                                      ImageIntegration::applicationSessionDatabasePath()));
    m_gate->open();
    ASSERT_TRUE(ends());
    EXPECT_TRUE(process->runView()->wasSuccessful());
}

} // namespace an::tests::observatory

namespace an::tests::observatory
{

// A project is not left while a run of one of its jobs is on its way: the run writes into the project's folder and
// records there what it makes, and a project opened in its place would take those records while the run went on
// writing into a folder whose lock was let go. Closing the project is refused and said; once the run has ended it
// closes.
TEST_F(IntegrationTask, AProjectIsNotLeftWhileARunOfItsJobIsOnItsWay)
{
    jobsGetAProject(true);
    ASSERT_NE(launchAndRun(), nullptr);
    ASSERT_TRUE(core().projects().isOpen()) << "the job was given no project";
    const QString folder = core().projects().currentFolder();
    ASSERT_TRUE(m_process->runState().running());

    EXPECT_FALSE(core().projects().close()) << "the project was left under a run of its job";
    ASSERT_TRUE(core().projects().isOpen());
    EXPECT_EQ(core().projects().currentFolder(), folder);
    an::ui::AnSnackbar* const said = window().snackbar();
    ASSERT_NE(said, nullptr);
    EXPECT_TRUE(said->isVisible()) << "the refusal was not said";
    EXPECT_TRUE(said->text().contains(QStringLiteral("integration"), Qt::CaseInsensitive))
        << said->text().toStdString();

    m_gate->open();
    ASSERT_TRUE(ends());
    settle();
    EXPECT_TRUE(core().projects().close()) << "the project stayed once the run had ended";
}

} // namespace an::tests::observatory
