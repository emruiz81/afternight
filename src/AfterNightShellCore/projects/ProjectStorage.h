// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// What a project's storage asks of the person and what its clean-ups offer, read from the storage a project's report
/// measures: the question a heavy undo history asks once its project opens, the histories the compaction offers, the
/// intermediate frames a running integration still uses, and the compaction's dialog over the project's histories.

#include "AfterNightShellCoreExport.h"
#include "services/IntegrationJobs.h"

#include "dialogs/CompactHistoryDialog.h"

#include <cstdint>
#include <optional>
#include <vector>

class QWidget;

namespace an::ui
{
class IGlobalSettingsProvider;
} // namespace an::ui

namespace an::ui::shell
{

class ApplicationCore;
struct ProjectStorageReport;

/// The question a heavy undo history asks: the bytes the project's histories take, listed and unlisted, and the
/// gigabytes over which the settings ask.
struct HeavyHistoryQuestion
{
    std::uint64_t bytes = 0;
    int thresholdGb = 0;
};

/// Whether a project's undo history asks to be compacted: when its histories - those its images list and those none
/// lists - take more than the gigabytes (of 10^9 bytes) the settings ask about (`projects/compactAskThresholdGb`).
///
/// @param settings the global settings; null asks at the default threshold.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::optional<HeavyHistoryQuestion>
heavyHistoryQuestion(const ProjectStorageReport& report, an::ui::IGlobalSettingsProvider* settings);

/// The images whose history the compaction offers, in the project's order: those with a step, or with histories set
/// aside, each named by its file.
[[nodiscard]] AFTERNIGHTSHELLCORE_API std::vector<an::ui::CompactHistoryImage>
compactableHistories(const ProjectStorageReport& report);

/// Whether the intermediate frames are in use: an integration's run on its way reads and writes them, and none is
/// removed under it.
[[nodiscard]] AFTERNIGHTSHELLCORE_API bool intermediateFramesInUse(const std::vector<OpenIntegration>& open);

/// The compaction's dialog over a project's storage: the histories it offers, planned and compacted by the project's
/// history binder, and the histories no image lists, removed by the project service with `parent` as the asker.
/// Deleted when it closes.
[[nodiscard]] AFTERNIGHTSHELLCORE_API an::ui::CompactHistoryDialog*
makeCompactHistoryDialog(ApplicationCore& core, const ProjectStorageReport& report, QWidget* parent);

} // namespace an::ui::shell
