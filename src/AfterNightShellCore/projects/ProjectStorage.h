// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// What a project's storage asks of the person, read from the storage a project's report measures: the question a heavy
/// undo history asks once its project opens, and the intermediate frames a running integration still uses. A model: the
/// compaction's dialog is made by `services/CompactHistoryDialogs.h`.

#include "AfterNightShellCoreExport.h"
#include "services/IntegrationJobs.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace an::ui
{
class IGlobalSettingsProvider;
} // namespace an::ui

namespace an::ui::shell
{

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

/// Whether the intermediate frames are in use: an integration's run on its way reads and writes them, and none is
/// removed under it.
[[nodiscard]] AFTERNIGHTSHELLCORE_API bool intermediateFramesInUse(const std::vector<OpenIntegration>& open);

/// Whether the intermediate frames are in use by a process open: a run of Image Integration's on its way, or one of
/// Image Integration Lite's, which writes the same folders.
[[nodiscard]] AFTERNIGHTSHELLCORE_API bool intermediateFramesInUse(const OpenProcessRegistry& open);

} // namespace an::ui::shell
