// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// Leaving a project and putting its workspaces back, as any shell does it: when a project cannot be left, how its
/// images close with it, how a shell's workspaces become the ones the project lists, and where a view the project
/// restores is docked. The shell does what they decide with its own dock areas.

#include "AfterNightShellCoreExport.h"
#include "projects/ProjectDocument.h"
#include "services/IntegrationJobs.h"

#include <QString>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

class ImageViewControl;

namespace an::ui::shell
{

class WorkspaceModel;

/// Why a project cannot be left now.
enum class ProjectLeaveRefusal : std::uint8_t
{
    /// Its images are still opening: an arrangement half restored is not one to keep, and the images on their way
    /// would arrive with no project.
    ImagesStillOpening,
    /// A run of one of its jobs is on its way, writing into the project's folder and recording there what it makes.
    IntegrationRunning
};

/// Whether a project can be left now.
///
/// @param restoring whether its arrangement is being put back, its images opening.
/// @param open the Image Integrations open.
/// @param projectFolder the project's folder.
/// @return the first reason it cannot, in the enumeration's order; none when it can.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::optional<ProjectLeaveRefusal>
projectLeaveRefusal(bool restoring, const std::vector<OpenIntegration>& open, const QString& projectFolder);

/// Closes a project's images as it is left, each asked about as Close asks: one the person keeps stays open, and keeps
/// the project.
AFTERNIGHTSHELLCORE_API void closeProjectImages(const std::vector<ImageViewControl*>& views);

/// How a shell's workspaces become the ones a project lists: those it holds renamed to the project's names, the others
/// made under the ids the project lists, those the project does not list closed - their views float - and the order
/// the project lists them in.
struct ProjectWorkspacePlan
{
    /// Each an id and its name.
    std::vector<std::pair<QString, QString>> renamed;
    std::vector<std::pair<QString, QString>> made;
    std::vector<QString> closed;
    std::vector<QString> order;
};

/// The plan that makes a shell's workspaces the ones a project lists; nothing to do when it lists none.
[[nodiscard]] AFTERNIGHTSHELLCORE_API ProjectWorkspacePlan
planProjectWorkspaces(const WorkspaceModel& model, const std::vector<ProjectWorkspace>& listed);

/// The workspace a view a project restores is docked in: the one the project lists it in while the shell holds it;
/// the one shown otherwise, or the current one when none is shown.
[[nodiscard]] AFTERNIGHTSHELLCORE_API QString restoredViewWorkspace(const WorkspaceModel& model, const QString& listed,
                                                                    const QString& shown);

} // namespace an::ui::shell
