// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The compaction of a project's undo histories as a shell opens it: the histories it offers, read from the project's
/// storage report, and its dialog over the project's history binder and the project service. The projects' units are
/// models and make no widget; this makes the dialog.

#include "AfterNightShellCoreExport.h"

#include "dialogs/CompactHistoryDialog.h"

#include <vector>

class QWidget;

namespace an::ui::shell
{

class ApplicationCore;
struct ProjectStorageReport;

/// The images whose history the compaction offers, in the project's order: those with a step, or with histories set
/// aside, each named by its file.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::vector<an::ui::CompactHistoryImage>
compactableHistories(const ProjectStorageReport& report);

/// The compaction's dialog over a project's storage: the histories it offers, planned and compacted by the project's
/// history binder, and the histories no image lists, removed by the project service with `parent` as the asker.
/// Deleted when it closes.
[[nodiscard]] AFTERNIGHTSHELLCORE_API an::ui::CompactHistoryDialog*
makeCompactHistoryDialog(ApplicationCore& core, const ProjectStorageReport& report, QWidget* parent);

} // namespace an::ui::shell
