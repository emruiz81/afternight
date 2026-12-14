// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The integration jobs as a shell offers them: where they are read from - the application's session database and the
/// open project's - which Image Integration open holds a job, and which jobs run now. Image Integration keeps one
/// session at a time, so a job is opened in the Image Integration open, or in one launched for it.

#include "AfterNightShellCoreExport.h"

#include "controls/ProcessPresentation.h"

#include <QString>

#include <cstddef>
#include <optional>
#include <vector>

class TopLevelProcessBaseControl;

namespace an::ui::shell
{

class OpenProcessRegistry;
class ProjectService;

/// An Image Integration open, as the jobs read it: its process, the job it holds - its session in its database - and
/// its run.
struct OpenIntegration
{
    TopLevelProcessBaseControl* process = nullptr;
    QString databasePath;
    QString session;
    an::ui::ProcessRunState run;

    /// The folder of the project its run writes into; empty when its run is of no project.
    QString runProjectFolder;
};

/// Whether an Image Integration Lite run is on its way: it writes the frames the full process's jobs write.
[[nodiscard]] AFTERNIGHTSHELLCORE_API bool integrationLiteRunning(const OpenProcessRegistry& open);

/// Where jobs are read from: a session database, and the name of the project it is the database of, empty for the
/// application's.
struct IntegrationJobPlace
{
    QString databasePath;
    QString projectName;

    [[nodiscard]] bool operator==(const IntegrationJobPlace&) const = default;
};

/// A job an Image Integration open runs now, and what its run reports.
struct IntegrationJobUnderway
{
    QString databasePath;
    QString session;
    QString text;
    std::optional<double> progress;

    [[nodiscard]] bool operator==(const IntegrationJobUnderway&) const = default;
};

/// The Image Integrations open, in the order they were opened.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::vector<OpenIntegration> openIntegrations(const OpenProcessRegistry& open);

/// Whether a process is an Image Integration.
[[nodiscard]] AFTERNIGHTSHELLCORE_API bool isImageIntegration(const TopLevelProcessBaseControl* process);

/// Which of the Image Integrations open holds a job: its session, in the same session database.
///
/// @return its place among `open`; none when none holds it.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::optional<std::size_t>
integrationHolding(const std::vector<OpenIntegration>& open, const QString& databasePath, const QString& session);

/// Where the jobs are read from: the application's session database, then the open project's - in the project's
/// integration folder - named by the project.
///
/// @param applicationDatabase the session database outside any project.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::vector<IntegrationJobPlace>
integrationJobPlaces(const QString& applicationDatabase, const ProjectService& projects);

/// The jobs that run now: each Image Integration open whose run is on its way, with what it reports.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::vector<IntegrationJobUnderway>
integrationJobsUnderway(const std::vector<OpenIntegration>& open);

/// Opens a job's session in an Image Integration, which then holds it.
///
/// @return whether it was opened; false for a process that is no Image Integration.
AFTERNIGHTSHELLCORE_API bool openIntegrationJob(TopLevelProcessBaseControl& integration, const QString& databasePath,
                                                const QString& session);

} // namespace an::ui::shell
