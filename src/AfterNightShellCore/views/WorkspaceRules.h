// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The rules of a shell's workspaces that no dock area decides: which close for being left empty, and the lock of a
/// workspace's arrangement - recorded with the workspace, and let go before the workspace closes, so nothing it locked
/// stays refused.

#include "AfterNightShellCoreExport.h"
#include "views/DockLayoutOperations.h"

#include <QString>

#include <cstddef>
#include <vector>

namespace an::ui::shell
{

class WorkspaceModel;

/// Where a workspace stands, for whether it closes for being left empty.
struct WorkspaceStanding
{
    QString id;

    /// It is in a window of its own.
    bool detached = false;

    /// It is the workspace on screen.
    bool onScreen = false;

    /// It has a page, and its page shows a view over its whole page.
    bool hasPage = true;
    bool shownWhole = false;

    /// The views docked in it.
    std::size_t docked = 0;
};

/// The workspaces that close for being left empty, in the order given: those no view is docked in, but the one on
/// screen, one in a window of its own, one with no page or whose page shows a view over its whole page - and always
/// one left.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::vector<QString>
workspacesLeftEmpty(const std::vector<WorkspaceStanding>& workspaces);

/// Locks or unlocks a workspace's arrangement and records it with the workspace.
AFTERNIGHTSHELLCORE_API void setWorkspaceLocked(DockLayoutOperations& docks, WorkspaceModel& model, const QString& id,
                                                const DockTarget& target, bool locked);

/// Lets a workspace's lock go, as the workspace closes: nothing it locked stays refused.
AFTERNIGHTSHELLCORE_API void releaseWorkspaceLock(DockLayoutOperations& docks, const DockTarget& target);

} // namespace an::ui::shell
