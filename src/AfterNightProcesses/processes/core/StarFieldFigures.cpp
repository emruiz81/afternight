// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// One reading of the engine's field summary, for the registration and the star profiler.

#include "stdafx.hpp"

#include "processes/core/StarFieldFigures.h"

#include "processes/core/RegistrationMetricsPersistenceTypes.h"

namespace an::ui::processes
{

StarFieldFigures starFieldFigures(const an::StarFieldSummary& summary) noexcept
{
    StarFieldFigures figures;
    figures.stars = summary.starCount;
    figures.fullWidth = summary.medianFullWidth;
    figures.fullWidthArcseconds = summary.medianFullWidthArcseconds;
    figures.roundness = summary.medianRoundness;
    if (summary.medianRoundness.has_value())
    {
        figures.eccentricity = registrationEccentricityFromRoundness(*summary.medianRoundness);
    }
    figures.signalToNoise = summary.medianSignalToNoise;
    figures.quality = summary.quality;
    figures.background = summary.channel.background;
    figures.backgroundNoise = summary.channel.backgroundNoise;
    figures.medianAbsoluteDeviation = summary.channel.medianAbsoluteDeviation;
    figures.robustScale = summary.channel.robustScale;
    return figures;
}

} // namespace an::ui::processes
