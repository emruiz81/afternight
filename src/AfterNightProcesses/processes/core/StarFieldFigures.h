// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// What a frame's stars say about the frame, in the figures a registration records for each frame and the star
/// profiler shows over its list: one reading of the engine's field summary, so the two say the same numbers of the
/// same stars.
#pragma once

#include "AfterNightProcessesExport.h"

#include <AfterNightEngine/Algorithms/Stars/StarProfile.h>

#include <cstdint>
#include <optional>

namespace an::ui::processes
{

/// A field's figures. A figure no star qualified for is absent, as the engine's summary states it.
struct StarFieldFigures
{
    /// How many stars the figures were taken over.
    std::uint32_t stars = 0u;

    /// The median full width, in pixels.
    std::optional<double> fullWidth;

    /// The median full width in arc seconds, present when the stars were measured at a stated plate scale.
    std::optional<double> fullWidthArcseconds;

    /// The median roundness: a star's minor width over its major.
    std::optional<double> roundness;

    /// The median eccentricity as a registration states it: one less the median roundness.
    std::optional<double> eccentricity;

    /// The median signal to noise.
    std::optional<double> signalToNoise;

    /// The figure a registration ranks frames by: larger is better.
    std::optional<double> quality;

    /// The sky level of the channel the stars were found in, in fractions of full scale.
    double background = 0.0;

    /// The noise of that sky.
    double backgroundNoise = 0.0;

    /// The channel's median absolute deviation.
    std::optional<double> medianAbsoluteDeviation;

    /// The channel's robust scale.
    std::optional<double> robustScale;

    [[nodiscard]] bool operator==(const StarFieldFigures&) const = default;
};

/// The figures of an engine field summary.
///
/// @param summary the summary.
/// @return its figures.
[[nodiscard]] AFTERNIGHTPROCESSES_API StarFieldFigures starFieldFigures(const an::StarFieldSummary& summary) noexcept;

} // namespace an::ui::processes
