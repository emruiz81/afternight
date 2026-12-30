// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// The lights a group is normalized to: how the application ranks a group's lights for one, which the manifest does
/// before a run, and which of those it names a stage of the run finds among the lights it reads.

#include "processes/ImageIntegration/model/FrameId.h"
#include "processes/ImageIntegration/model/FrameQuality.h"
#include "processes/ImageIntegration/workflow/WorkflowManifest.h"

#include <QString>

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

class WorkflowExecutionCounterAccumulator;

namespace ImageIntegration
{

/// Whether a person named the light a group is normalized to. A person who asks to name one and names none leaves the
/// choice to the application.
[[nodiscard]] bool normalizationReferenceNamedByHand(const StackingSettings& settings);

/// How many lights the application normalizes a group to: one, or as many as its local normalization integrates.
[[nodiscard]] std::size_t automaticNormalizationReferenceCount(const StackingSettings& settings);

/// A group's lights from the best normalization reference to the worst: by the figure its local normalization is told
/// to rank them by, else by their quality score.
///
/// @param lights the group's lights.
/// @param settings the group's settings.
/// @param getMetrics what the registration measured of a light, when it did.
/// @param getFilter a light's filter, which its quality is scored within.
/// @return the ranked lights; empty when none is measured.
[[nodiscard]] std::vector<FrameId>
rankNormalizationReferences(const std::vector<FrameId>& lights, const StackingSettings& settings,
                            const std::function<std::optional<FrameQualityMetrics>(const FrameId&)>& getMetrics,
                            const std::function<QString(const FrameId&)>& getFilter);

/// Where a run's registration recorded what it measured of a group's lights.
struct RecordedRegistrationMetrics
{
    QString databasePath;
    std::optional<int> settingsVersion;
    WorkflowExecutionCounterAccumulator* counters = nullptr;
};

/// The lights a stage normalizes a group to.
struct GroupNormalizationReferences
{
    /// The lights used, the one the others are brought to first. Empty only when the light a person named is not among
    /// the lights the stage reads: nobody chose another.
    std::vector<FrameId> used;
    /// The lights the manifest names that the stage does not read.
    std::vector<FrameId> notRead;
};

/// Which lights a stage normalizes a group to: those the manifest names that are among the lights the stage reads. The
/// application names them before any light of a first run is measured, so when the stage reads none of them the best of
/// the lights it does read takes their place, ranked as the manifest ranks a group already measured; a later run then
/// names the same light. The normalization and the stack each ask, over the lights each reads, and so agree.
///
/// @param group the group.
/// @param lights the lights the stage reads.
/// @param recorded the registration's records, read only when a light has to be chosen.
[[nodiscard]] GroupNormalizationReferences normalizationReferencesAmong(const WorkflowManifest::IntegrationGroup& group,
                                                                        const std::vector<FrameId>& lights,
                                                                        const RecordedRegistrationMetrics& recorded);

/// What a run says of a group normalized without every light the manifest names.
[[nodiscard]] QString normalizationReferencesNotReadText(const GroupNormalizationReferences& references);

} // namespace ImageIntegration
