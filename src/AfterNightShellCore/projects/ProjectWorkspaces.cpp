// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "projects/ProjectWorkspaces.h"

#include "views/WorkspaceModel.h"

#include "controls/ImageViewControl.h"

#include <QDir>
#include <QPointer>

#include <algorithm>

namespace an::ui::shell
{

std::optional<ProjectLeaveRefusal> projectLeaveRefusal(const bool restoring, const std::vector<OpenIntegration>& open,
                                                       const QString& projectFolder)
{
    if (restoring)
    {
        return ProjectLeaveRefusal::ImagesStillOpening;
    }
    const bool running = std::any_of(open.begin(), open.end(), [&projectFolder](const OpenIntegration& integration) {
        return integration.run.running() && !integration.runProjectFolder.isEmpty() &&
               QDir(integration.runProjectFolder) == QDir(projectFolder);
    });
    if (running)
    {
        return ProjectLeaveRefusal::IntegrationRunning;
    }
    return std::nullopt;
}

void closeProjectImages(const std::vector<ImageViewControl*>& views)
{
    std::vector<QPointer<ImageViewControl>> closing;
    for (ImageViewControl* const view : views)
    {
        closing.emplace_back(view);
    }
    for (const QPointer<ImageViewControl>& view : closing)
    {
        if (view.isNull() || !view->checkPendingChangesAndAskUserBeforeClosing() ||
            !view->checkProcessAttachedAndAskUserBeforeClosing())
        {
            continue;
        }
        view->deepClose();
    }
}

ProjectWorkspacePlan planProjectWorkspaces(const WorkspaceModel& model, const std::vector<ProjectWorkspace>& listed)
{
    ProjectWorkspacePlan plan;
    if (listed.empty())
    {
        return plan;
    }
    const auto isListed = [&listed](const QString& id) {
        return std::any_of(listed.begin(), listed.end(),
                           [&id](const ProjectWorkspace& workspace) { return workspace.id == id; });
    };
    for (const ProjectWorkspace& workspace : listed)
    {
        (model.find(workspace.id) != nullptr ? plan.renamed : plan.made).emplace_back(workspace.id, workspace.name);
        plan.order.push_back(workspace.id);
    }
    for (const Workspace& workspace : model.workspaces())
    {
        if (!isListed(workspace.id))
        {
            plan.closed.push_back(workspace.id);
        }
    }
    return plan;
}

QString restoredViewWorkspace(const WorkspaceModel& model, const QString& listed, const QString& shown)
{
    if (!listed.isEmpty() && model.find(listed) != nullptr)
    {
        return listed;
    }
    return shown.isEmpty() ? model.current() : shown;
}

} // namespace an::ui::shell
