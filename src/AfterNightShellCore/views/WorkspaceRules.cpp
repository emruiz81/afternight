// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "views/WorkspaceRules.h"

#include "views/WorkspaceModel.h"

namespace an::ui::shell
{

std::vector<QString> workspacesLeftEmpty(const std::vector<WorkspaceStanding>& workspaces)
{
    std::vector<QString> closing;
    std::size_t left = workspaces.size();
    for (const WorkspaceStanding& workspace : workspaces)
    {
        if (left <= 1u)
        {
            break;
        }
        if (workspace.detached || workspace.onScreen || !workspace.hasPage || workspace.shownWhole ||
            workspace.docked > 0u)
        {
            continue;
        }
        closing.push_back(workspace.id);
        --left;
    }
    return closing;
}

void setWorkspaceLocked(DockLayoutOperations& docks, WorkspaceModel& model, const QString& id, const DockTarget& target,
                        const bool locked)
{
    if (target.mainWindow == nullptr)
    {
        return;
    }
    if (locked)
    {
        docks.lock(target);
    }
    else
    {
        docks.unlock(target);
    }
    (void)model.setLocked(id, locked);
}

void releaseWorkspaceLock(DockLayoutOperations& docks, const DockTarget& target)
{
    if (target.mainWindow != nullptr && docks.isLocked(target))
    {
        docks.unlock(target);
    }
}

} // namespace an::ui::shell
