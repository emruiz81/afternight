// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// Image Integration and the application's projects, which it reaches through one interface and knows nothing more
/// of. A run that starts with no project open asks for one in its output folder; the job then is the project's - its
/// session is moved into the project's own database, and it is recorded in the project by its name and its folder -
/// and what the run made are the project's images. A run in a project that is open asks for none and joins it. Where
/// the application's projects answer that the job gets none - the setting is off - or where there are none to ask,
/// the job stays outside any project, as it always was. And a window made while a project is open keeps its session in
/// the project's database and its job's folder under the project's.

#include "Test_ImageIntegration/ui/IntegrationPageCase.h"
#include "Test_ImageIntegration/workflow/FixturePipeline.h"

#include "app/JobProjects.h"
#include "controls/TopLevelProcessBaseControl.h"
#include "processes/ImageIntegration/core/SqliteConnection.h"
#include "processes/ImageIntegration/persistence/IntegrationDatabase.h"
#include "processes/ImageIntegration/tabs/SummaryTab.h"
#include "processes/ImageIntegration/ui_models/IntegrationJobsModel.h"
#include "processes/ImageIntegration/widgets/WorkflowRunView.h"
#include "processes/ImageIntegration/workflow/WorkflowExecutionController.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPair>
#include <QPointer>
#include <QSqlQuery>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTextEdit>

#include <memory>
#include <optional>
#include <stdexcept>

namespace an::tests::integration
{
namespace
{

using an::ui::JobProject;

/// The application's projects, as a case states them, keeping what a job asked and said.
class RecordingProjects final : public an::ui::IJobProjects
{
public:
    /// States itself as the projects of the application `context` stands for, for as long as it lives.
    explicit RecordingProjects(ProcessWindowContext& context) : m_context(context)
    {
        m_context.jobProjects = this;
    }

    ~RecordingProjects()
    {
        m_context.jobProjects = nullptr;
    }

    RecordingProjects(const RecordingProjects&) = delete;
    RecordingProjects& operator=(const RecordingProjects&) = delete;

    [[nodiscard]] std::optional<JobProject> openProject() const override
    {
        return open;
    }

    [[nodiscard]] std::optional<JobProject> projectForJob(const QString& outputFolder,
                                                          const QStringList& objectCards) override
    {
        asked.append(outputFolder);
        cards.append(objectCards);
        if (!makesProjects)
        {
            return std::nullopt;
        }
        // The folder is the project from now on.
        JobProject made;
        made.folder = outputFolder;
        made.name = QDir(outputFolder).dirName();
        made.jobsFolder = QDir(outputFolder).filePath(QStringLiteral("integration"));
        open = made;
        return open;
    }

    void recordJob(const JobProject& project, const QString& name, const QString& outputFolder) override
    {
        // As the application's projects do: nothing is recorded in a project that is not the open one.
        if (open.has_value() && *open == project)
        {
            jobs.append(qMakePair(name, outputFolder));
        }
    }

    void addJobImages(const JobProject& project, const QStringList& files) override
    {
        if (!open.has_value() || !(*open == project))
        {
            return;
        }
        images.append(files);
        for (qsizetype file = 0; file < files.size(); ++file)
        {
            imageProjects.append(project.folder);
        }
    }

    /// The project that is open; none until a case states one, or a job is given one.
    std::optional<JobProject> open;

    /// Whether a job that asks gets a project of its folder: what the setting decides.
    bool makesProjects = true;

    QStringList asked;

    /// The OBJECT cards each job that asked for a project said its frames state.
    QList<QStringList> cards;

    QList<QPair<QString, QString>> jobs;
    QStringList images;

    /// The folder of the project each image was recorded in.
    QStringList imageProjects;

private:
    ProcessWindowContext& m_context;
};

/// Whether a database holds a session of a name.
[[nodiscard]] bool holdsSession(const QString& databasePath, const QString& name)
{
    if (!QFileInfo(databasePath).isFile())
    {
        return false;
    }
    IntegrationDatabase database(databasePath);
    return database.initialize() && database.loadSessionResult(name).model.has_value();
}

[[nodiscard]] QString projectDatabase(const JobProject& project)
{
    return QDir(project.jobsFolder).filePath(QString::fromLatin1(ImageIntegration::kSessionDatabaseFileName));
}

/// The cases of a job that meets the application's projects: a process shown as a page, and the fixture pipeline.
class AutoProject : public IntegrationPageCase
{
protected:
    void TearDown() override
    {
        if (m_gate)
        {
            m_gate->open();
        }
        if (!m_process.isNull())
        {
            (void)pumpUntil([this]() { return !m_process->runState().running(); });
        }
        IntegrationPageCase::TearDown();
    }

    /// Starts the fixture pipeline with a stack from the process, into the case's output folder.
    bool startRun(ImageIntegrationProcess& process)
    {
        m_gate = std::make_shared<RunGate>();
        return process.startRun(fixtureManifestWithAStack(output()), fixturePipelineWithAStack(m_gate));
    }

    /// Lets the run go to its end and waits for it.
    [[nodiscard]] bool finish(ImageIntegrationProcess& process)
    {
        m_gate->open();
        return pumpUntil([&process]() { return !process.runState().running(); }) &&
               pumpUntil([&process]() { return process.runView() != nullptr && process.runView()->isFinished(); });
    }

    [[nodiscard]] QString output() const
    {
        return QDir::cleanPath(m_output.path());
    }

    QTemporaryDir m_output;
    std::shared_ptr<RunGate> m_gate;
};

/// The cases of where a window keeps its job.
class IntegrationPersistence : public AutoProject
{
};

} // namespace

// A run that starts with no project open asks for one in its output folder, once. The job is then the project's: its
// session is in the project's database and no longer in the one outside any project, it is recorded in the project by
// its name and its folder, and when the run ends what it made are the project's images.
TEST_F(AutoProject, ARunWithNoProjectOpenAsksForOneInItsOutputFolder)
{
    RecordingProjects projects(m_scope.context());
    ImageIntegrationProcess& process = openAsPage();
    ASSERT_TRUE(ImageIntegration::sameSessionDatabase(process.sessionDatabasePath(),
                                                      ImageIntegration::applicationSessionDatabasePath()));
    process.model()->setOutputDirectory(output());
    pump();

    ASSERT_TRUE(startRun(process));
    ASSERT_EQ(projects.asked.size(), 1);
    EXPECT_EQ(QDir::cleanPath(projects.asked.front()), output());
    ASSERT_TRUE(projects.open.has_value());

    // The job is the project's.
    const QString database = projectDatabase(*projects.open);
    EXPECT_TRUE(ImageIntegration::sameSessionDatabase(process.sessionDatabasePath(), database))
        << process.sessionDatabasePath().toStdString();
    EXPECT_TRUE(holdsSession(database, process.sessionName()));
    EXPECT_FALSE(holdsSession(ImageIntegration::applicationSessionDatabasePath(), kPageSession))
        << "the job is still listed outside any project";
    ASSERT_EQ(projects.jobs.size(), 1);
    EXPECT_EQ(projects.jobs.front().first, process.sessionName());
    EXPECT_EQ(QDir::cleanPath(projects.jobs.front().second), output());
    EXPECT_TRUE(projects.images.isEmpty()) << "nothing is the project's image before the run made it";

    ASSERT_TRUE(finish(process));
    ASSERT_TRUE(process.runView()->wasSuccessful());
    ASSERT_EQ(projects.images.size(), 1);
    EXPECT_EQ(QDir::cleanPath(projects.images.front()),
              QDir(output()).filePath(QString::fromLatin1(kFixtureStackedFile)));
    EXPECT_TRUE(QFileInfo(projects.images.front()).isFile());

    // What the page changes from here on is saved with the project's job.
    process.model()->addFrames(FrameType::Light, {lightFrame(output(), 1)});
    pump();
    ASSERT_TRUE(process.close());
    pump();
    IntegrationDatabase stored(database);
    ASSERT_TRUE(stored.initialize());
    const SessionLoadResult loaded = stored.loadSessionResult(kPageSession);
    ASSERT_TRUE(loaded.model.has_value());
    IntegrationDataModel read;
    read.fromJson(*loaded.model);
    EXPECT_EQ(read.lightFrames().size(), 1u);
}

// A re-run from a run's archive in the Summary's history is a launch as the others are: with no project open it asks
// for one in its output folder, and the job joins it as the run starts.
TEST_F(AutoProject, ARerunFromARunsArchiveJoinsAProjectAsItStarts)
{
    RecordingProjects projects(m_scope.context());
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    pump();
    const QDir archive(QDir(output()).filePath(QStringLiteral("history/20260101_120000_000")));
    ASSERT_TRUE(QDir().mkpath(archive.path()));
    {
        QJsonObject run;
        run.insert(QStringLiteral("manifest"), fixtureManifestWithAStack(output()).toJson());
        QFile file(archive.filePath(QStringLiteral("workflow_manifest.json")));
        ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(QJsonDocument(run).toJson(QJsonDocument::Indented));
    }
    SummaryTab* const summary = process.findChild<SummaryTab*>();
    ASSERT_NE(summary, nullptr);

    emit summary->rerunRequested(archive.path());
    pump();
    ASSERT_EQ(projects.asked.size(), 1) << "the re-run asked for no project";
    EXPECT_EQ(QDir::cleanPath(projects.asked.front()), output());
    ASSERT_EQ(projects.jobs.size(), 1) << "the job did not join the project";
    EXPECT_EQ(projects.jobs.front().first, process.sessionName());
    EXPECT_TRUE(process.runProject().has_value());
    EXPECT_TRUE(pumpUntil([&process]() { return !process.runState().running(); }));
}

// A run that ends before its executor ran - its preparation failed - says why in the run's log, rather than ending with
// "Workflow Failed" alone: the executor that would have said it never ran.
TEST_F(AutoProject, APreparationThatFailsSaysWhyInTheRunsLog)
{
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    pump();
    const QString reason = QStringLiteral("the folder of the lights could not be read");
    WorkflowExecutionController controller(process.model(), &process);
    ASSERT_TRUE(controller.runAsyncPrepared(
        [reason]() -> WorkflowManifest { throw std::runtime_error(reason.toStdString()); }));
    ASSERT_TRUE(pumpUntil([&process]() { return process.runView() != nullptr && process.runView()->isFinished(); }));
    EXPECT_TRUE(process.runView()->wasFailed());
    const auto* const log = process.runView()->findChild<QTextEdit*>(QStringLiteral("workflowLogText"));
    ASSERT_NE(log, nullptr);
    EXPECT_TRUE(log->toPlainText().contains(reason))
        << "the run's log does not say why: " << log->toPlainText().toStdString();
    EXPECT_TRUE(pumpUntil([&process]() { return !process.runState().running(); }));
}

// A stored session the window refused at its opening - and said it kept as it is - is kept as it is when the job joins
// a project at its first run: its row is still where it was, refused as it was, rather than deleted with the move.
TEST_F(AutoProject, AStoredSessionTheWindowRefusedIsKeptWhenTheJobJoinsAProject)
{
    const QString kept = ImageIntegration::applicationSessionDatabasePath();
    {
        IntegrationDatabase database(kept);
        ASSERT_TRUE(database.initialize());
        ASSERT_TRUE(database.saveSession(kPageSession, IntegrationDataModel().toJson()));
    }
    {
        // The row of the model's JSON alone states no format, as a session of another version does.
        ::core::SqliteConnection connection(kept, QStringLiteral("AutoProjectRefusedSession"));
        ASSERT_TRUE(connection.open());
        QSqlQuery update(connection.db());
        update.prepare(QStringLiteral("UPDATE sessions SET data_json = :data WHERE name = :name"));
        update.bindValue(
            QStringLiteral(":data"),
            QString::fromUtf8(QJsonDocument(IntegrationDataModel().toJson()).toJson(QJsonDocument::Compact)));
        update.bindValue(QStringLiteral(":name"), kPageSession);
        ASSERT_TRUE(update.exec());
    }
    const auto refused = [&kept]() {
        IntegrationDatabase database(kept);
        return database.initialize() && !database.loadSessionResult(kPageSession).error.isEmpty();
    };
    ASSERT_TRUE(refused());

    RecordingProjects projects(m_scope.context());
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    pump();
    ASSERT_TRUE(startRun(process));
    ASSERT_EQ(projects.jobs.size(), 1) << "the job did not join the project";
    EXPECT_TRUE(refused()) << "the session the window kept as it was is gone, or written over";
    ASSERT_TRUE(finish(process));
    EXPECT_TRUE(refused());
}

// A job that asks for a project tells the application's projects the OBJECT card of each light it stacks - a light
// left out is none of them - so that a project made for it is about their object.
TEST_F(AutoProject, AJobAsksForAProjectWithTheObjectCardsOfItsLights)
{
    RecordingProjects projects(m_scope.context());
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    FrameInfo leftOut = lightFrame(output(), 3);
    leftOut.metadata = FrameMetadata(FrameType::Light, QSize(64, 48), 120.0, -10.0, 800, 1, QStringLiteral("L"),
                                     QStringLiteral("M 31"), QDateTime::currentDateTimeUtc(), QString());
    leftOut.excluded = true;
    process.model()->addFrames(FrameType::Light, {lightFrame(output(), 1), lightFrame(output(), 2), leftOut});
    pump();

    ASSERT_TRUE(startRun(process));
    ASSERT_EQ(projects.cards.size(), 1);
    EXPECT_EQ(projects.cards.front(), (QStringList{QStringLiteral("M 42"), QStringLiteral("M 42")}));
    ASSERT_TRUE(finish(process));
}

// A second run of the job asks for no project: it runs in the one it was given, and is recorded there once more -
// which the project keeps as one job.
TEST_F(AutoProject, OnceTheJobRunsInAProjectItAsksForNoOther)
{
    RecordingProjects projects(m_scope.context());
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    ASSERT_TRUE(startRun(process));
    ASSERT_TRUE(finish(process));
    ASSERT_EQ(projects.asked.size(), 1);

    ASSERT_TRUE(startRun(process));
    EXPECT_EQ(projects.asked.size(), 1) << "a project is open: none is asked for";
    ASSERT_TRUE(finish(process));
    EXPECT_EQ(projects.jobs.size(), 2);
    EXPECT_EQ(projects.jobs.back().first, projects.jobs.front().first);
    EXPECT_EQ(projects.images.size(), 2);
}

// A run in a project that is open asks for none: the job joins the open project, whatever folder it writes to.
TEST_F(AutoProject, ARunInAnOpenProjectJoinsItAndAsksForNone)
{
    QTemporaryDir projectFolder;
    ASSERT_TRUE(projectFolder.isValid());
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    pump();
    // The project is opened after the window was made: the window's session is still the one outside any project.
    RecordingProjects projects(m_scope.context());
    projects.open = JobProject{QDir::cleanPath(projectFolder.path()), QStringLiteral("Open"),
                               QDir(projectFolder.path()).filePath(QStringLiteral("integration"))};

    ASSERT_TRUE(startRun(process));
    EXPECT_TRUE(projects.asked.isEmpty());
    EXPECT_TRUE(ImageIntegration::sameSessionDatabase(process.sessionDatabasePath(), projectDatabase(*projects.open)));
    ASSERT_EQ(projects.jobs.size(), 1);
    EXPECT_EQ(QDir::cleanPath(projects.jobs.front().second), output());
    ASSERT_TRUE(finish(process));
    EXPECT_EQ(projects.images.size(), 1);
}

// What a run made is the project's that the run joined, whichever project is open when it ends: a project opened
// while the run was on its way takes nothing of it.
TEST_F(AutoProject, AProjectOpenedDuringARunTakesNothingOfWhatTheRunMade)
{
    RecordingProjects projects(m_scope.context());
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    pump();
    ASSERT_TRUE(startRun(process));
    ASSERT_TRUE(projects.open.has_value());

    // Another project is the open one by the time the run ends.
    QTemporaryDir otherFolder;
    ASSERT_TRUE(otherFolder.isValid());
    const JobProject other{QDir::cleanPath(otherFolder.path()), QStringLiteral("Other"),
                           QDir(otherFolder.path()).filePath(QStringLiteral("integration"))};
    projects.open = other;
    ASSERT_TRUE(finish(process));
    ASSERT_TRUE(process.runView()->wasSuccessful());
    EXPECT_FALSE(projects.imageProjects.contains(other.folder))
        << "what the run made became the images of a project opened during the run";
}

// A job kept in a project is that project's. Run again while another project is open, it is not moved into the open
// one - its own project would go on listing a job its database no longer held - and it is not recorded there.
TEST_F(AutoProject, AJobOfOneProjectIsNotMovedIntoAnotherThatIsOpen)
{
    RecordingProjects projects(m_scope.context());
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    pump();
    ASSERT_TRUE(startRun(process));
    ASSERT_TRUE(projects.open.has_value());
    const JobProject own = *projects.open;
    ASSERT_TRUE(finish(process));
    const QString name = process.sessionName();
    ASSERT_TRUE(holdsSession(projectDatabase(own), name));
    const qsizetype jobsBefore = projects.jobs.size();
    const qsizetype imagesBefore = projects.images.size();

    QTemporaryDir otherFolder;
    ASSERT_TRUE(otherFolder.isValid());
    const JobProject other{QDir::cleanPath(otherFolder.path()), QStringLiteral("Other"),
                           QDir(otherFolder.path()).filePath(QStringLiteral("integration"))};
    projects.open = other;
    ASSERT_TRUE(startRun(process));
    EXPECT_TRUE(ImageIntegration::sameSessionDatabase(process.sessionDatabasePath(), projectDatabase(own)))
        << "the job was moved into the project that happened to be open: "
        << process.sessionDatabasePath().toStdString();
    EXPECT_TRUE(holdsSession(projectDatabase(own), name)) << "the job's own project no longer holds it";
    EXPECT_FALSE(holdsSession(projectDatabase(other), process.sessionName()));
    EXPECT_EQ(projects.jobs.size(), jobsBefore) << "the job was recorded in a project it is not of";
    ASSERT_TRUE(finish(process));
    EXPECT_EQ(projects.images.size(), imagesBefore) << "what the run made was recorded in a project it is not of";
}

// Where the application's projects give the job none - the setting is off - the job stays outside any project: its
// session where it was, nothing recorded, and the run as it always was.
TEST_F(AutoProject, AJobGivenNoProjectStaysOutsideAny)
{
    RecordingProjects projects(m_scope.context());
    projects.makesProjects = false;
    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());

    ASSERT_TRUE(startRun(process));
    EXPECT_EQ(projects.asked.size(), 1);
    EXPECT_TRUE(ImageIntegration::sameSessionDatabase(process.sessionDatabasePath(),
                                                      ImageIntegration::applicationSessionDatabasePath()));
    ASSERT_TRUE(finish(process));
    EXPECT_TRUE(process.runView()->wasSuccessful());
    EXPECT_TRUE(projects.jobs.isEmpty());
    EXPECT_TRUE(projects.images.isEmpty());
    EXPECT_FALSE(QFileInfo::exists(QDir(output()).filePath(QStringLiteral("integration"))));
}

// A job of the same name that the project already holds, which writes to another folder, is another job: the one
// that joins takes a name of its own and writes over nothing.
TEST_F(AutoProject, AJobThatJoinsWritesOverNoJobOfTheProject)
{
    QTemporaryDir projectFolder;
    ASSERT_TRUE(projectFolder.isValid());
    const JobProject open{QDir::cleanPath(projectFolder.path()), QStringLiteral("Open"),
                          QDir(projectFolder.path()).filePath(QStringLiteral("integration"))};
    // The project holds a job named as the window's session, which writes elsewhere.
    ASSERT_TRUE(QDir().mkpath(open.jobsFolder));
    {
        IntegrationDataModel other;
        other.setOutputDirectory(QDir(projectFolder.path()).filePath(QStringLiteral("integration/other")));
        other.addFrames(FrameType::Light, {lightFrame(output(), 1), lightFrame(output(), 2)});
        IntegrationDatabase store(projectDatabase(open));
        ASSERT_TRUE(store.saveSession(kPageSession, other.toJson())) << store.lastError().toStdString();
    }

    ImageIntegrationProcess& process = openAsPage();
    process.model()->setOutputDirectory(output());
    RecordingProjects projects(m_scope.context());
    projects.open = open;
    ASSERT_TRUE(startRun(process));
    EXPECT_NE(process.sessionName(), kPageSession) << "the job took the name of one the project holds";
    EXPECT_TRUE(holdsSession(projectDatabase(open), process.sessionName()));
    ASSERT_EQ(projects.jobs.size(), 1);
    EXPECT_EQ(projects.jobs.front().first, process.sessionName());
    ASSERT_TRUE(finish(process));

    // The job that was there is as it was.
    IntegrationDatabase store(projectDatabase(open));
    ASSERT_TRUE(store.initialize());
    const SessionLoadResult kept = store.loadSessionResult(kPageSession);
    ASSERT_TRUE(kept.model.has_value());
    IntegrationDataModel read;
    read.fromJson(*kept.model);
    EXPECT_EQ(read.lightFrames().size(), 2u);
}

// A window made while a project is open keeps its session in the project's database and its job's folder under the
// project's; made with none open, in the database outside any project, with no folder of its own.
TEST_F(IntegrationPersistence, PathsComeFromTheProject)
{
    QTemporaryDir projectFolder;
    ASSERT_TRUE(projectFolder.isValid());
    const QString jobsFolder = QDir(QDir::cleanPath(projectFolder.path())).filePath(QStringLiteral("integration"));
    {
        RecordingProjects projects(m_scope.context());
        projects.open = JobProject{QDir::cleanPath(projectFolder.path()), QStringLiteral("Carina"), jobsFolder};
        ImageIntegrationProcess& process = openAsWindow();
        const QString database =
            QDir(jobsFolder).filePath(QString::fromLatin1(ImageIntegration::kSessionDatabaseFileName));
        EXPECT_TRUE(ImageIntegration::sameSessionDatabase(process.sessionDatabasePath(), database))
            << process.sessionDatabasePath().toStdString();
        EXPECT_TRUE(QFileInfo(database).isFile());
        EXPECT_EQ(QDir::cleanPath(process.model()->outputDirectory()),
                  QDir(jobsFolder).filePath(process.sessionName()));
        EXPECT_FALSE(QFileInfo::exists(process.model()->outputDirectory())) << "a job's folder is made by its run";

        // What the window holds is saved there, and nothing of it outside the project.
        process.model()->addFrames(FrameType::Light, {lightFrame(output(), 1), lightFrame(output(), 2)});
        pump();
        ASSERT_TRUE(process.close());
        pump();
        delete m_process.data();
        pump();
        EXPECT_TRUE(holdsSession(database, kPageSession));
        EXPECT_FALSE(holdsSession(ImageIntegration::applicationSessionDatabasePath(), kPageSession));
        EXPECT_TRUE(projects.asked.isEmpty());
    }

    // With no project open: the database outside any project, and no folder until the person names one.
    RecordingProjects none(m_scope.context());
    ImageIntegrationProcess& outside = openAsWindow();
    EXPECT_TRUE(ImageIntegration::sameSessionDatabase(outside.sessionDatabasePath(),
                                                      ImageIntegration::applicationSessionDatabasePath()));
    EXPECT_TRUE(outside.model()->outputDirectory().isEmpty());
}

// The application ending deletes the window without closing it: what the window holds is saved as it goes, though it
// changed a moment before and no autosave has run since.
TEST_F(IntegrationPersistence, WhatTheWindowHoldsIsSavedWhenTheApplicationEnds)
{
    RecordingProjects none(m_scope.context());
    ImageIntegrationProcess& process = openAsWindow();
    const QString database = process.sessionDatabasePath();
    process.model()->addFrames(FrameType::Light, {lightFrame(output(), 1), lightFrame(output(), 2)});
    pump();

    an::ui::destroyProcessWindowsAtExit({QPointer<TopLevelProcessBaseControl>(m_process.data())});
    ASSERT_TRUE(m_process.isNull());
    IntegrationDatabase store(database);
    ASSERT_TRUE(store.initialize());
    const SessionLoadResult kept = store.loadSessionResult(kPageSession);
    ASSERT_TRUE(kept.model.has_value()) << "no session was saved";
    IntegrationDataModel read;
    read.fromJson(*kept.model);
    EXPECT_EQ(read.lightFrames().size(), 2u) << "the session saved is not what the window held";
}

} // namespace an::tests::integration
