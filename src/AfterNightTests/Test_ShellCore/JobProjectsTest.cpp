// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// A project for a job, with no widget. A job about to run into a folder with no project open gets a project there:
// made of the folder, whatever the job keeps in it, named as the folder, stating that an integration job made it and
// about the object its frames' OBJECT cards agree on; once for a folder, the project it is being opened from then on;
// none with the setting off, and none while a project is open. What a job is and what its run made are recorded in the
// open project. And what such a project takes on disk: the job's files in the project's own folder are its integration
// data, its runs' archives among them, the frames a run can make again are counted apart, and cleaning them frees
// exactly what the report counts.

#include "projects/JobProjects.h"
#include "projects/ProjectService.h"
#include "projects/ProjectStorage.h"
#include "projects/ProjectWorkspaces.h"
#include "services/CompactHistoryDialogs.h"
#include "services/IntegrationJobs.h"

#include "ShellCoreTestSupport.h"

#include "app/JobProjects.h"
#include "controls/ImageHistoryIndex.h"
#include "controls/settings/SettingsKeys.h"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QThreadPool>

#include <cstdint>
#include <memory>
#include <optional>

namespace
{

using an::tests::shellcore::MemorySettings;
using an::ui::JobProject;
using an::ui::shell::JobProjects;
using an::ui::shell::ProjectCreateRequest;
using an::ui::shell::ProjectDocument;
using an::ui::shell::ProjectObjectSource;
using an::ui::shell::ProjectOrigin;
using an::ui::shell::ProjectOutcome;
using an::ui::shell::ProjectRefusal;
using an::ui::shell::ProjectService;
using an::ui::shell::ProjectStorageReport;

/// The bytes of every file below a folder.
[[nodiscard]] std::uint64_t bytesBelow(const QString& folder)
{
    std::uint64_t bytes = 0;
    QDirIterator files(folder, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (files.hasNext())
    {
        files.next();
        bytes += static_cast<std::uint64_t>(files.fileInfo().size());
    }
    return bytes;
}

/// A project service over a root of the case's own, settings held in memory, and what answers a job from them.
class JobProjectsCase : public ::testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_TRUE(m_root.isValid());
        m_service = std::make_unique<ProjectService>();
        m_service->setSettings(&m_settings);
        m_jobs = std::make_unique<JobProjects>(*m_service);
        m_jobs->setSettings(&m_settings);
        JobProjects::Hooks hooks;
        hooks.made = [this]() { ++m_made; };
        hooks.opened = [this]() { ++m_opened; };
        hooks.refused = [this](const ProjectOutcome& outcome) { m_refused.push_back(outcome); };
        m_jobs->setHooks(std::move(hooks));
    }

    void TearDown() override
    {
        m_jobs.reset();
        m_service.reset();
    }

    [[nodiscard]] QString under(const QString& relative) const
    {
        return QDir(QDir::cleanPath(m_root.path())).filePath(relative);
    }

    /// Writes a file of a size under the root; its path.
    QString write(const QString& relative, const qint64 size) const
    {
        const QString path = under(relative);
        EXPECT_TRUE(QDir().mkpath(QFileInfo(path).absolutePath()));
        QFile file(path);
        EXPECT_TRUE(file.open(QIODevice::WriteOnly));
        EXPECT_EQ(file.write(QByteArray(static_cast<int>(size), 'x')), size);
        return path;
    }

    /// An output folder as a run leaves it: a master, a stacked image, the frames it made on its way, the record of
    /// its last run and the archive of the run.
    QString jobFolder(const QString& name) const
    {
        (void)write(name + QStringLiteral("/masters/master_dark.fit"), 4000);
        (void)write(name + QStringLiteral("/stacked_L.fit"), 3000);
        (void)write(name + QStringLiteral("/calibrated_lights/light_001_cal.fit"), 7000);
        (void)write(name + QStringLiteral("/registered_lights/light_001_reg.fit"), 5000);
        (void)write(name + QStringLiteral("/last_run.json"), 100);
        (void)write(name + QStringLiteral("/history/20261118_010203_000/workflow_manifest.json"), 600);
        (void)write(name + QStringLiteral("/history/20261118_010203_000/workflow_report.html"), 900);
        return under(name);
    }

    /// Measures what the open project takes on disk, and waits for the report.
    [[nodiscard]] ProjectStorageReport measure() const
    {
        std::optional<ProjectStorageReport> measured;
        m_service->storageReport(*QCoreApplication::instance(),
                                 [&measured](const ProjectStorageReport& report) { measured = report; });
        QElapsedTimer waited;
        waited.start();
        while (!measured.has_value() && waited.elapsed() < 20000)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        }
        EXPECT_TRUE(measured.has_value()) << "the storage was not measured";
        return measured.value_or(ProjectStorageReport{});
    }

    QTemporaryDir m_root;
    MemorySettings m_settings;
    std::unique_ptr<ProjectService> m_service;
    std::unique_ptr<JobProjects> m_jobs;
    int m_made = 0;
    int m_opened = 0;
    std::vector<ProjectOutcome> m_refused;
};

} // namespace

// A job about to run with no project open gets one in its output folder: the folder becomes the project, named as the
// folder, stating that an integration job made it, and nothing of what the job keeps there is touched.
TEST_F(JobProjectsCase, AJobRunWithNoProjectGetsOneInItsOutputFolder)
{
    const QString folder = jobFolder(QStringLiteral("Carina Nebula"));
    const std::uint64_t before = bytesBelow(folder);
    EXPECT_FALSE(m_jobs->openProject().has_value());

    const std::optional<JobProject> project = m_jobs->projectForJob(folder, {});
    ASSERT_TRUE(project.has_value());
    EXPECT_EQ(QDir::cleanPath(project->folder), QDir::cleanPath(folder));
    EXPECT_EQ(project->name, QStringLiteral("Carina Nebula"));
    EXPECT_EQ(QDir::cleanPath(project->jobsFolder), QDir(folder).filePath(QStringLiteral("integration")));
    EXPECT_EQ(m_made, 1);
    EXPECT_EQ(m_opened, 0);
    EXPECT_TRUE(m_refused.empty());

    ASSERT_TRUE(m_service->isOpen());
    const ProjectDocument* const open = m_service->current();
    ASSERT_NE(open, nullptr);
    EXPECT_EQ(open->name, QStringLiteral("Carina Nebula"));
    EXPECT_EQ(open->origin, ProjectOrigin::IntegrationJob);
    EXPECT_TRUE(ProjectService::isProjectFolder(folder));
    EXPECT_TRUE(QFileInfo(QDir(folder).filePath(QStringLiteral("integration"))).isDir());
    EXPECT_TRUE(QFileInfo(QDir(folder).filePath(QStringLiteral("workspaces"))).isDir());
    EXPECT_EQ(m_jobs->openProject(), project);

    // What the job kept there is as it was.
    EXPECT_EQ(QFileInfo(QDir(folder).filePath(QStringLiteral("stacked_L.fit"))).size(), 3000);
    EXPECT_EQ(QFileInfo(QDir(folder).filePath(QStringLiteral("calibrated_lights/light_001_cal.fit"))).size(), 7000);
    EXPECT_EQ(
        QFileInfo(QDir(folder).filePath(QStringLiteral("history/20261118_010203_000/workflow_report.html"))).size(),
        900);
    EXPECT_GE(bytesBelow(folder), before);
}

// A project made for a job is about the object its frames' OBJECT cards agree on, read from those cards and kept in
// its document: blanks around and inside a card and its case do not make another object, and a frame that states none
// says nothing either way. Opened again for another job, the project keeps the object it states.
TEST_F(JobProjectsCase, AProjectMadeForAJobIsAboutTheObjectItsFramesAgreeOn)
{
    const QString folder = jobFolder(QStringLiteral("Carina"));
    ASSERT_TRUE(m_jobs
                    ->projectForJob(folder, {QStringLiteral("NGC 3372"), QString(), QStringLiteral(" ngc  3372 "),
                                             QStringLiteral("NGC 3372")})
                    .has_value());
    ASSERT_NE(m_service->current(), nullptr);
    ASSERT_TRUE(m_service->current()->object.has_value()) << "the project states no object";
    EXPECT_EQ(m_service->current()->object->name, QStringLiteral("NGC 3372"));
    EXPECT_EQ(m_service->current()->object->source, ProjectObjectSource::ObjectCard);

    // The document says so: the project opened again reads it, and a job of other frames does not change it.
    ASSERT_TRUE(m_service->close());
    ASSERT_TRUE(m_jobs->projectForJob(folder, {QStringLiteral("M 42")}).has_value());
    ASSERT_NE(m_service->current(), nullptr);
    ASSERT_TRUE(m_service->current()->object.has_value());
    EXPECT_EQ(m_service->current()->object->name, QStringLiteral("NGC 3372"));
    EXPECT_EQ(m_service->current()->object->source, ProjectObjectSource::ObjectCard);
}

// Frames that name different objects give a project made for their job no object - it is about several - and so do
// frames none of which states one, and a job with no frames.
TEST_F(JobProjectsCase, FramesThatDisagreeOrStateNoObjectGiveTheProjectNone)
{
    const QString mixed = jobFolder(QStringLiteral("Mixed"));
    ASSERT_TRUE(m_jobs->projectForJob(mixed, {QStringLiteral("M 42"), QStringLiteral("M 43"), QString()}).has_value());
    ASSERT_NE(m_service->current(), nullptr);
    EXPECT_FALSE(m_service->current()->object.has_value()) << m_service->current()->object->name.toStdString();
    ASSERT_TRUE(m_service->close());

    const QString none = jobFolder(QStringLiteral("None"));
    ASSERT_TRUE(m_jobs->projectForJob(none, {QString(), QStringLiteral("  ")}).has_value());
    ASSERT_NE(m_service->current(), nullptr);
    EXPECT_FALSE(m_service->current()->object.has_value()) << m_service->current()->object->name.toStdString();
    ASSERT_TRUE(m_service->close());

    const QString noFrames = jobFolder(QStringLiteral("No Frames"));
    ASSERT_TRUE(m_jobs->projectForJob(noFrames, {}).has_value());
    ASSERT_NE(m_service->current(), nullptr);
    EXPECT_FALSE(m_service->current()->object.has_value()) << m_service->current()->object->name.toStdString();
}

// A folder gets one project, however many runs go into it: the project it already is is opened.
TEST_F(JobProjectsCase, AFolderGetsOneProjectAndItIsOpenedFromThenOn)
{
    const QString folder = jobFolder(QStringLiteral("Once"));
    ASSERT_TRUE(m_jobs->projectForJob(folder, {}).has_value());
    const QString id = m_service->current()->id;
    ASSERT_TRUE(m_service->close());
    ASSERT_FALSE(m_service->isOpen());

    const std::optional<JobProject> again = m_jobs->projectForJob(folder, {});
    ASSERT_TRUE(again.has_value());
    EXPECT_EQ(m_service->current()->id, id) << "a second project was made of the folder";
    EXPECT_EQ(m_made, 1);
    EXPECT_EQ(m_opened, 1);

    // A folder a person made a project of is used the same way.
    ASSERT_TRUE(m_service->close());
    ProjectCreateRequest request;
    request.name = QStringLiteral("Made By Hand");
    request.location = under(QString());
    const ProjectOutcome made = m_service->create(request);
    ASSERT_TRUE(made.ok()) << made.why.toStdString();
    const QString handMade = made.folder;
    ASSERT_TRUE(m_service->close());
    const std::optional<JobProject> used = m_jobs->projectForJob(handMade, {});
    ASSERT_TRUE(used.has_value());
    EXPECT_EQ(m_service->current()->origin, ProjectOrigin::User) << "the project that was there is the one used";
    EXPECT_EQ(m_made, 1);
    EXPECT_EQ(m_opened, 2);
}

// With the setting off no project is made, and the folder is left as it is; a job that names no folder gets none.
TEST_F(JobProjectsCase, NoneIsMadeWithTheSettingOff)
{
    const QString folder = jobFolder(QStringLiteral("Off"));
    (void)m_settings.upsert(QString::fromLatin1(SettingsKeys::PROJECTS_CREATE_FOR_INTEGRATION_JOBS),
                            QStringLiteral("0"));
    EXPECT_FALSE(m_jobs->projectForJob(folder, {}).has_value());
    EXPECT_FALSE(m_service->isOpen());
    EXPECT_FALSE(ProjectService::isProjectFolder(folder));
    EXPECT_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("integration"))));
    EXPECT_EQ(m_made, 0);
    EXPECT_TRUE(m_refused.empty()) << "a setting that asks for none is no refusal";

    (void)m_settings.upsert(QString::fromLatin1(SettingsKeys::PROJECTS_CREATE_FOR_INTEGRATION_JOBS),
                            QStringLiteral("1"));
    EXPECT_FALSE(m_jobs->projectForJob(QString(), {}).has_value());
    EXPECT_FALSE(m_service->isOpen());
    EXPECT_TRUE(m_jobs->projectForJob(folder, {}).has_value());
}

// A job that runs while a project is open runs in that project: none is made of its folder.
TEST_F(JobProjectsCase, NoneIsMadeWhileAProjectIsOpen)
{
    ProjectCreateRequest request;
    request.name = QStringLiteral("Open Already");
    request.location = under(QString());
    ASSERT_TRUE(m_service->create(request).ok());
    const QString open = m_service->currentFolder();
    const QString folder = jobFolder(QStringLiteral("Elsewhere"));

    EXPECT_FALSE(m_jobs->projectForJob(folder, {}).has_value());
    EXPECT_EQ(m_service->currentFolder(), open);
    EXPECT_FALSE(ProjectService::isProjectFolder(folder));
    const std::optional<JobProject> seen = m_jobs->openProject();
    ASSERT_TRUE(seen.has_value());
    EXPECT_EQ(seen->name, QStringLiteral("Open Already"));
    EXPECT_EQ(QDir::cleanPath(seen->jobsFolder), QDir(open).filePath(QStringLiteral("integration")));
}

// A folder no project can be made of - a file's path - is told as a refusal, and the job gets no project.
TEST_F(JobProjectsCase, AFolderThatCannotHoldAProjectIsToldAndTheJobGetsNone)
{
    const QString file = write(QStringLiteral("not-a-folder.fit"), 10);
    EXPECT_FALSE(m_jobs->projectForJob(file, {}).has_value());
    EXPECT_FALSE(m_service->isOpen());
    ASSERT_EQ(m_refused.size(), 1u);
    ASSERT_TRUE(m_refused.front().refusal.has_value());
    EXPECT_EQ(*m_refused.front().refusal, ProjectRefusal::InvalidLocation);
    EXPECT_FALSE(m_refused.front().why.isEmpty());
}

// A job is recorded in the open project once, by its name and the folder its runs write to, and what its run made
// are the project's images, each once; a file the run names and did not leave is none.
TEST_F(JobProjectsCase, TheJobAndWhatItsRunMadeAreRecordedInTheProject)
{
    const QString folder = jobFolder(QStringLiteral("Recorded"));
    const std::optional<an::ui::JobProject> joined = m_jobs->projectForJob(folder, {});
    ASSERT_TRUE(joined.has_value());

    m_jobs->recordJob(*joined, QStringLiteral("last_session"), folder);
    m_jobs->recordJob(*joined, QStringLiteral("last_session"), folder);
    ASSERT_EQ(m_service->current()->integrations.size(), 1u);
    EXPECT_EQ(m_service->current()->integrations.front().name, QStringLiteral("last_session"));
    EXPECT_EQ(QDir::cleanPath(m_service->current()->integrations.front().folder), QDir::cleanPath(folder));
    EXPECT_FALSE(m_service->current()->integrations.front().id.isEmpty());

    const QString stacked = QDir(folder).filePath(QStringLiteral("stacked_L.fit"));
    const QString master = QDir(folder).filePath(QStringLiteral("masters/master_dark.fit"));
    m_jobs->addJobImages(*joined,
                         {stacked, master, QDir(folder).filePath(QStringLiteral("never_written.fit")), QString()});
    m_jobs->addJobImages(*joined, {stacked});
    ASSERT_EQ(m_service->current()->images.size(), 2u);
    EXPECT_NE(m_service->imageFor(stacked), nullptr);
    EXPECT_NE(m_service->imageFor(master), nullptr);

    // The record is the document's: a project opened again holds it.
    ASSERT_TRUE(m_service->close());
    ASSERT_TRUE(m_service->open(folder).ok());
    EXPECT_EQ(m_service->current()->integrations.size(), 1u);
    EXPECT_EQ(m_service->current()->images.size(), 2u);

    // With no project open nothing is recorded, and nothing fails.
    ASSERT_TRUE(m_service->close());
    m_jobs->recordJob(*joined, QStringLiteral("last_session"), folder);
    m_jobs->addJobImages(*joined, {stacked});
    EXPECT_FALSE(m_service->isOpen());
}

// A job and what its run made are recorded in the project the run joined and in no other: a project opened while the
// run was on its way takes neither, and the run's own project, opened again, records them.
TEST_F(JobProjectsCase, WhatARunMadeIsRecordedOnlyInTheProjectTheRunJoined)
{
    const QString folder = jobFolder(QStringLiteral("Joined"));
    const std::optional<an::ui::JobProject> joined = m_jobs->projectForJob(folder, {});
    ASSERT_TRUE(joined.has_value());
    const QString stacked = QDir(folder).filePath(QStringLiteral("stacked_L.fit"));
    ASSERT_TRUE(QFileInfo(stacked).isFile());

    // Another project is the open one by the time the run ends.
    ASSERT_TRUE(m_service->close());
    ProjectCreateRequest request;
    request.name = QStringLiteral("Opened Meanwhile");
    request.location = m_root.path();
    const ProjectOutcome other = m_service->create(request);
    ASSERT_TRUE(other.ok()) << other.why.toStdString();
    m_jobs->recordJob(*joined, QStringLiteral("last_session"), folder);
    m_jobs->addJobImages(*joined, {stacked});
    EXPECT_TRUE(m_service->current()->integrations.empty()) << "a job was recorded in a project it did not join";
    EXPECT_TRUE(m_service->current()->images.empty())
        << "what a run made became the images of a project opened during the run";

    // The run's own project, open again, takes them.
    ASSERT_TRUE(m_service->close());
    ASSERT_TRUE(m_service->open(folder).ok());
    m_jobs->recordJob(*joined, QStringLiteral("last_session"), folder);
    m_jobs->addJobImages(*joined, {stacked});
    EXPECT_EQ(m_service->current()->integrations.size(), 1u);
    EXPECT_NE(m_service->imageFor(stacked), nullptr);
}

// A project made of a folder that holds files is made beside them, a folder that is a project already is answered as
// one to open, and a project that is not made leaves the folder as it was.
TEST_F(JobProjectsCase, CreateInFolderMakesAProjectOfAFolderThatHoldsFiles)
{
    const QString folder = jobFolder(QStringLiteral("Held"));
    const QString notes = write(QStringLiteral("Held/notes.md"), 42);
    ProjectCreateRequest request;
    request.name = QStringLiteral("Held");
    request.origin = ProjectOrigin::IntegrationJob;
    const ProjectOutcome made = m_service->createInFolder(folder, request);
    ASSERT_TRUE(made.ok()) << made.why.toStdString();
    EXPECT_EQ(QDir::cleanPath(made.folder), QDir::cleanPath(folder));
    EXPECT_EQ(QFileInfo(notes).size(), 42) << "notes that were there were written over";
    EXPECT_EQ(m_service->current()->origin, ProjectOrigin::IntegrationJob);

    ASSERT_TRUE(m_service->close());
    const ProjectOutcome again = m_service->createInFolder(folder, request);
    ASSERT_FALSE(again.ok());
    EXPECT_EQ(*again.refusal, ProjectRefusal::AlreadyAProject);

    // A folder that is not there is made; a name that is none is refused and nothing is made.
    const QString fresh = under(QStringLiteral("Fresh Output"));
    request.name = QString();
    const ProjectOutcome unnamed = m_service->createInFolder(fresh, request);
    ASSERT_FALSE(unnamed.ok());
    EXPECT_EQ(*unnamed.refusal, ProjectRefusal::InvalidName);
    EXPECT_FALSE(QFileInfo::exists(fresh));
    request.name = QStringLiteral("Fresh Output");
    const ProjectOutcome freshMade = m_service->createInFolder(fresh, request);
    ASSERT_TRUE(freshMade.ok()) << freshMade.why.toStdString();
    EXPECT_TRUE(ProjectService::isProjectFolder(fresh));
}

// What a project made of a job's folder takes on disk: the job's files in the project's own folder are its
// integration data, its runs' archives among them and not undo history; the frames a run can make again are counted
// apart; and the parts add up to the folder.
TEST_F(JobProjectsCase, TheStorageOfAProjectMadeOfAJobsFolderCountsTheJobsFiles)
{
    const QString folder = jobFolder(QStringLiteral("Counted"));
    ASSERT_TRUE(m_jobs->projectForJob(folder, {}).has_value());
    // A job made in the project keeps its folder under the project's integration folder.
    (void)write(QStringLiteral("Counted/integration/second/stacked_R.fit"), 2000);
    (void)write(QStringLiteral("Counted/integration/second/ca_corrected_lights/light_001_ca.fit"), 1000);

    const ProjectStorageReport report = measure();
    EXPECT_FALSE(report.measuredOnGuiThread);
    EXPECT_EQ(report.intermediateBytes, 7000u + 5000u + 1000u);
    EXPECT_EQ(report.integrationBytes, 4000u + 3000u + 100u + 600u + 900u + 2000u);
    EXPECT_EQ(report.unlistedHistoryBytes, 0u) << "a run's archive was counted as undo history";
    EXPECT_EQ(report.historyBytes, 0u);
    EXPECT_EQ(report.historyBytes + report.unlistedHistoryBytes + report.integrationBytes + report.intermediateBytes +
                  report.otherBytes,
              bytesBelow(folder));
}

// In a project a person made, what lies in its own folder beside its integration folder is not a job's.
TEST_F(JobProjectsCase, AProjectMadeByAPersonCountsOnlyItsIntegrationFolder)
{
    ProjectCreateRequest request;
    request.name = QStringLiteral("By Hand");
    request.location = under(QString());
    ASSERT_TRUE(m_service->create(request).ok());
    (void)write(QStringLiteral("By Hand/calibrated_lights/stray.fit"), 500);
    (void)write(QStringLiteral("By Hand/integration/job/registered_lights/light_reg.fit"), 800);
    (void)write(QStringLiteral("By Hand/integration/job/stacked.fit"), 300);

    const ProjectStorageReport report = measure();
    EXPECT_EQ(report.intermediateBytes, 800u);
    EXPECT_EQ(report.integrationBytes, 300u);
    EXPECT_GE(report.otherBytes, 500u);
}

// Cleaning the intermediate frames removes the folders the report counts as them, and nothing else, and frees exactly
// what the report said.
TEST_F(JobProjectsCase, CleaningTheIntermediateFramesFreesWhatTheReportCounts)
{
    const QString folder = jobFolder(QStringLiteral("Cleaned"));
    ASSERT_TRUE(m_jobs->projectForJob(folder, {}).has_value());
    (void)write(QStringLiteral("Cleaned/integration/second/registered_lights/deep/light_reg.fit"), 1500);
    (void)write(QStringLiteral("Cleaned/integration/second/stacked_R.fit"), 2000);
    const ProjectStorageReport before = measure();
    ASSERT_EQ(before.intermediateBytes, 7000u + 5000u + 1500u);

    std::optional<std::uint64_t> freed;
    m_service->cleanIntermediateFrames(*QCoreApplication::instance(),
                                       [&freed](const std::uint64_t bytes) { freed = bytes; });
    EXPECT_FALSE(freed.has_value()) << "the frames were removed before the call returned";
    QElapsedTimer waited;
    waited.start();
    while (!freed.has_value() && waited.elapsed() < 20000)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    ASSERT_TRUE(freed.has_value());
    EXPECT_EQ(*freed, before.intermediateBytes);

    EXPECT_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("calibrated_lights"))));
    EXPECT_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("registered_lights"))));
    EXPECT_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("integration/second/registered_lights"))));
    // What a run keeps is where it was.
    EXPECT_EQ(QFileInfo(QDir(folder).filePath(QStringLiteral("stacked_L.fit"))).size(), 3000);
    EXPECT_EQ(QFileInfo(QDir(folder).filePath(QStringLiteral("masters/master_dark.fit"))).size(), 4000);
    EXPECT_EQ(QFileInfo(QDir(folder).filePath(QStringLiteral("integration/second/stacked_R.fit"))).size(), 2000);
    EXPECT_TRUE(
        QFileInfo::exists(QDir(folder).filePath(QStringLiteral("history/20261118_010203_000/workflow_report.html"))));

    const ProjectStorageReport after = measure();
    EXPECT_EQ(after.intermediateBytes, 0u);
    EXPECT_EQ(after.integrationBytes, before.integrationBytes);
}

// Whoever asks for a clean may go before it ends - the window, as the application closes. The frames are removed all
// the same, and nothing is told to what is no longer there.
TEST_F(JobProjectsCase, ACleanWhoseAskerWentRemovesTheFramesAndTellsNothing)
{
    const QString folder = jobFolder(QStringLiteral("Left"));
    ASSERT_TRUE(m_jobs->projectForJob(folder, {}).has_value());

    bool told = false;
    auto asker = std::make_unique<QObject>();
    m_service->cleanIntermediateFrames(*asker, [&told](const std::uint64_t /*bytes*/) { told = true; });
    asker.reset();
    // The worker ends and what it posted is delivered, as the application's shutdown delivers it.
    QThreadPool::globalInstance()->waitForDone();
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();

    EXPECT_FALSE(told) << "the clean told an asker that had gone";
    EXPECT_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("calibrated_lights"))));
    EXPECT_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("registered_lights"))));
}

// The same of a storage report: one that lands after its asker has gone is dropped, and one whose asker lives is told.
TEST_F(JobProjectsCase, AStorageReportWhoseAskerWentIsDropped)
{
    const QString folder = jobFolder(QStringLiteral("Measured"));
    ASSERT_TRUE(m_jobs->projectForJob(folder, {}).has_value());

    bool toldTheOneThatWent = false;
    bool toldTheOneThatStayed = false;
    auto gone = std::make_unique<QObject>();
    QObject stays;
    m_service->storageReport(*gone, [&toldTheOneThatWent](const ProjectStorageReport&) { toldTheOneThatWent = true; });
    m_service->storageReport(stays,
                             [&toldTheOneThatStayed](const ProjectStorageReport&) { toldTheOneThatStayed = true; });
    gone.reset();
    QThreadPool::globalInstance()->waitForDone();
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();

    EXPECT_FALSE(toldTheOneThatWent) << "the report was told to an asker that had gone";
    EXPECT_TRUE(toldTheOneThatStayed);
}

// The undo histories no image of the project lists are named by the storage report and removed when asked: only the
// ones no image has now, never a name that is no history's folder, and never the history of an image the project
// still holds.
TEST_F(JobProjectsCase, TheHistoriesNoImageListsAreNamedAndRemovedWhenAsked)
{
    ProjectCreateRequest request;
    request.name = QStringLiteral("Unlisted");
    request.location = m_root.path();
    const ProjectOutcome made = m_service->create(request);
    ASSERT_TRUE(made.ok()) << made.why.toStdString();
    const QString folder = made.folder;
    const QString relative = QDir(m_root.path()).relativeFilePath(folder);
    const QString captured = write(relative + QStringLiteral("/Captures/L.fits"), 100);
    const an::ui::shell::ProjectImage* const image =
        m_service->addImage(captured, an::ui::shell::ProjectImageKind::Image);
    ASSERT_NE(image, nullptr);
    const QString imageId = image->id;
    // The history of the image the project holds, and of two it no longer holds.
    const QString kept = write(relative + QStringLiteral("/history/") + imageId + QStringLiteral("/step_1.xisf"), 5000);
    const QString orphan = write(relative + QStringLiteral("/history/orphan-1/step_1.xisf"), 7000);
    const QString other = write(relative + QStringLiteral("/history/orphan_2/steps/step_1.xisf"), 2000);
    const QString outside = write(relative + QStringLiteral("/notes.txt"), 40);

    const ProjectStorageReport report = measure();
    EXPECT_EQ(report.unlistedHistoryBytes, 9000u);
    QStringList named = report.unlistedHistories;
    named.sort();
    EXPECT_EQ(named, (QStringList{QStringLiteral("orphan-1"), QStringLiteral("orphan_2")}));

    // Asked with more than the report named: an image's own history, and names that are no history's folder.
    std::optional<std::uint64_t> freed;
    m_service->removeUnlistedHistories(*QCoreApplication::instance(),
                                       report.unlistedHistories + QStringList{imageId, QStringLiteral(".."),
                                                                              QStringLiteral("../Captures"),
                                                                              QStringLiteral("no-such-history")},
                                       [&freed](const std::uint64_t bytes) { freed = bytes; });
    QElapsedTimer waited;
    waited.start();
    while (!freed.has_value() && waited.elapsed() < 20000)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    ASSERT_TRUE(freed.has_value()) << "the removal was not told";
    EXPECT_EQ(*freed, 9000u);
    EXPECT_FALSE(QFileInfo::exists(QFileInfo(orphan).absolutePath()));
    EXPECT_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("history/orphan_2"))));
    EXPECT_TRUE(QFileInfo(kept).isFile()) << "the history of an image the project holds was removed";
    EXPECT_TRUE(QFileInfo(captured).isFile()) << "a file outside the history folder was removed";
    EXPECT_TRUE(QFileInfo(outside).isFile());
    (void)other;

    const ProjectStorageReport after = measure();
    EXPECT_EQ(after.unlistedHistoryBytes, 0u);
    EXPECT_TRUE(after.unlistedHistories.isEmpty());
    EXPECT_EQ(after.historyBytes, report.historyBytes);
}

// A history no image lists may still be finishing its writes when its removal is asked for: the view that had it
// closed, and the history writes its index on a worker a moment later. The removal waits for those writes, as a
// compaction does, and then removes what they left too - begun at once, it left the index it had not seen and the
// folder with it, which the storage went on counting.
TEST_F(JobProjectsCase, AnUnlistedHistoryStillBeingWrittenIsRemovedOnceItsWritesHaveLanded)
{
    ProjectCreateRequest request;
    request.name = QStringLiteral("Closing");
    request.location = m_root.path();
    const ProjectOutcome made = m_service->create(request);
    ASSERT_TRUE(made.ok()) << made.why.toStdString();
    const QString relative = QDir(m_root.path()).relativeFilePath(made.folder);
    const QString step = write(relative + QStringLiteral("/history/closing-1/step_1.xisf"), 3000);
    const QString history = QFileInfo(step).absolutePath();
    const ProjectStorageReport report = measure();
    ASSERT_EQ(report.unlistedHistories, QStringList{QStringLiteral("closing-1")});

    // The history whose view has just closed says it is finishing its writes there.
    namespace detail = an::ui::history::detail;
    const std::uint64_t owner = detail::noteHistoryClosing(history);
    std::optional<std::uint64_t> freed;
    m_service->removeUnlistedHistories(*QCoreApplication::instance(), report.unlistedHistories,
                                       [&freed](const std::uint64_t bytes) { freed = bytes; });
    QElapsedTimer waited;
    waited.start();
    while (waited.elapsed() < 300)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    EXPECT_FALSE(freed.has_value()) << "the removal did not wait for the history finishing its writes there";

    // Its last write lands, and it says so.
    (void)write(relative + QStringLiteral("/history/closing-1/index.json"), 200);
    detail::noteHistoryClosed(history, owner);
    waited.restart();
    while (!freed.has_value() && waited.elapsed() < 20000)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    }
    ASSERT_TRUE(freed.has_value()) << "the removal was not told";
    EXPECT_EQ(*freed, 3200u);
    EXPECT_FALSE(QFileInfo::exists(history)) << "the history's last write was left behind, and its folder with it";
    EXPECT_EQ(measure().unlistedHistoryBytes, 0u);
}

// The integration jobs are read from the application's session database and, while a project is open, from the
// project's, in its integration folder, named by the project.
TEST_F(JobProjectsCase, TheIntegrationJobsAreReadFromTheApplicationsDatabaseAndTheOpenProjects)
{
    const QString application = QDir(m_root.path()).filePath(QStringLiteral("application.db"));
    EXPECT_EQ(an::ui::shell::integrationJobPlaces(application, *m_service),
              (std::vector<an::ui::shell::IntegrationJobPlace>{{application, QString()}}));

    ProjectCreateRequest request;
    request.name = QStringLiteral("Veil Nebula");
    request.location = m_root.path();
    const ProjectOutcome made = m_service->create(request);
    ASSERT_TRUE(made.ok()) << made.why.toStdString();
    const QString database =
        QDir(m_service->currentFolder()).filePath(QStringLiteral("integration/image_integration_sessions.db"));
    EXPECT_EQ(an::ui::shell::integrationJobPlaces(application, *m_service),
              (std::vector<an::ui::shell::IntegrationJobPlace>{{application, QString()},
                                                               {database, QStringLiteral("Veil Nebula")}}));
}

// A job is held by the Image Integration open on its session in the same database - however the path is written -
// and by none other; the jobs that run now are those of the ones whose run is on its way, with what they report.
TEST(IntegrationJobs, AJobIsHeldByTheIntegrationOnItsSessionAndRunsWhileItsRunDoes)
{
    QTemporaryDir root;
    ASSERT_TRUE(root.isValid());
    const QString first = QDir(root.path()).filePath(QStringLiteral("a/image_integration_sessions.db"));
    const QString second = QDir(root.path()).filePath(QStringLiteral("b/image_integration_sessions.db"));
    std::vector<an::ui::shell::OpenIntegration> open(3);
    open[0].databasePath = first;
    open[0].session = QStringLiteral("M31");
    open[1].databasePath = second;
    open[1].session = QStringLiteral("M31");
    open[1].run = an::ui::runningState(QStringLiteral("Stacking"), 0.5);
    open[2].databasePath = first;
    open[2].session = QStringLiteral("M33");

    EXPECT_EQ(an::ui::shell::integrationHolding(open, second, QStringLiteral("M31")), std::optional<std::size_t>(1u));
    EXPECT_EQ(an::ui::shell::integrationHolding(open, QDir::toNativeSeparators(first), QStringLiteral("M33")),
              std::optional<std::size_t>(2u))
        << "the same database, written another way";
    EXPECT_EQ(an::ui::shell::integrationHolding(open, first, QStringLiteral("M42")), std::nullopt);
    EXPECT_EQ(an::ui::shell::integrationHolding({}, first, QStringLiteral("M31")), std::nullopt);

    EXPECT_EQ(an::ui::shell::integrationJobsUnderway(open),
              (std::vector<an::ui::shell::IntegrationJobUnderway>{
                  {second, QStringLiteral("M31"), QStringLiteral("Stacking"), 0.5}}));
    open[1].run.phase = an::ui::ProcessRunState::Phase::Succeeded;
    EXPECT_TRUE(an::ui::shell::integrationJobsUnderway(open).empty());
    EXPECT_FALSE(an::ui::shell::isImageIntegration(nullptr));
}

// A heavy undo history asks to be compacted once its histories - those its images list and those none lists - take
// more than the gigabytes the settings ask about, ten unless they say otherwise.
TEST_F(JobProjectsCase, AHeavyHistoryAsksToBeCompactedOverTheSettingsThreshold)
{
    an::ui::shell::ProjectStorageReport report;
    report.historyBytes = 6'000'000'000u;
    report.unlistedHistoryBytes = 3'000'000'000u;
    EXPECT_FALSE(an::ui::shell::heavyHistoryQuestion(report, &m_settings).has_value()) << "9 GB under the default 10";
    EXPECT_FALSE(an::ui::shell::heavyHistoryQuestion(report, nullptr).has_value());
    report.unlistedHistoryBytes = 4'000'000'001u;
    const std::optional<an::ui::shell::HeavyHistoryQuestion> asked =
        an::ui::shell::heavyHistoryQuestion(report, &m_settings);
    ASSERT_TRUE(asked.has_value()) << "the histories no image lists are counted";
    EXPECT_EQ(asked->bytes, 10'000'000'001u);
    EXPECT_EQ(asked->thresholdGb, 10);

    ASSERT_TRUE(
        m_settings.upsert(QString::fromLatin1(SettingsKeys::PROJECTS_COMPACT_ASK_THRESHOLD_GB), QStringLiteral("20")));
    EXPECT_FALSE(an::ui::shell::heavyHistoryQuestion(report, &m_settings).has_value());
    report.historyBytes = 17'000'000'000u;
    ASSERT_TRUE(an::ui::shell::heavyHistoryQuestion(report, &m_settings).has_value());
    EXPECT_EQ(an::ui::shell::heavyHistoryQuestion(report, &m_settings)->thresholdGb, 20);
}

// The compaction offers the images with a step or with histories set aside, in the project's order, each named by its
// file; the intermediate frames are in use while an integration's run is on its way.
TEST(ProjectStorage, TheCompactionOffersTheHistoriesThatKeepSomethingAndTheFramesWaitForARun)
{
    an::ui::shell::ProjectStorageReport report;
    report.images = {{QStringLiteral("a"), QStringLiteral("C:/data/M42.xisf"), 3u, 900u, 0u},
                     {QStringLiteral("b"), QStringLiteral("C:/data/M43.fits"), 0u, 0u, 0u},
                     {QStringLiteral("c"), QStringLiteral("C:/data/M44.tif"), 0u, 0u, 400u}};
    const std::vector<an::ui::CompactHistoryImage> offered = an::ui::shell::compactableHistories(report);
    ASSERT_EQ(offered.size(), 2u);
    EXPECT_EQ(offered[0].id, QStringLiteral("a"));
    EXPECT_EQ(offered[0].name, QStringLiteral("M42.xisf"));
    EXPECT_EQ(offered[0].steps, 3u);
    EXPECT_EQ(offered[0].bytes, 900u);
    EXPECT_EQ(offered[1].id, QStringLiteral("c"));
    EXPECT_EQ(offered[1].detachedBytes, 400u);

    std::vector<an::ui::shell::OpenIntegration> open(2);
    EXPECT_FALSE(an::ui::shell::intermediateFramesInUse(open));
    open[1].run = an::ui::runningState(QStringLiteral("Calibrating"));
    EXPECT_TRUE(an::ui::shell::intermediateFramesInUse(open));
    EXPECT_FALSE(an::ui::shell::intermediateFramesInUse({}));
}

// A project is not left while its images are still opening, nor while a run of one of its jobs - an integration whose
// run writes into the project's folder - is on its way; a run of another project's, or of none, does not hold it.
TEST(ProjectWorkspaces, AProjectIsNotLeftUnderItsOpeningImagesNorUnderItsRunningJob)
{
    QTemporaryDir root;
    ASSERT_TRUE(root.isValid());
    const QString folder = QDir(root.path()).filePath(QStringLiteral("Veil"));
    const QString other = QDir(root.path()).filePath(QStringLiteral("Orion"));
    std::vector<an::ui::shell::OpenIntegration> open(2);
    EXPECT_EQ(an::ui::shell::projectLeaveRefusal(false, open, folder), std::nullopt);
    EXPECT_EQ(an::ui::shell::projectLeaveRefusal(true, open, folder),
              std::optional(an::ui::shell::ProjectLeaveRefusal::ImagesStillOpening));
    open[0].run = an::ui::runningState();
    EXPECT_EQ(an::ui::shell::projectLeaveRefusal(false, open, folder), std::nullopt) << "a run of no project";
    open[0].runProjectFolder = other;
    EXPECT_EQ(an::ui::shell::projectLeaveRefusal(false, open, folder), std::nullopt) << "a run of another project";
    open[1].runProjectFolder = QDir::toNativeSeparators(folder);
    EXPECT_EQ(an::ui::shell::projectLeaveRefusal(false, open, folder), std::nullopt) << "a run that ended";
    open[1].run = an::ui::runningState();
    EXPECT_EQ(an::ui::shell::projectLeaveRefusal(false, open, folder),
              std::optional(an::ui::shell::ProjectLeaveRefusal::IntegrationRunning));
    EXPECT_EQ(an::ui::shell::projectLeaveRefusal(true, open, folder),
              std::optional(an::ui::shell::ProjectLeaveRefusal::ImagesStillOpening));
}
