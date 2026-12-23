// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The rejection a stack is recommended by its frame type and its frame count: what the stacking settings dialog
/// recommends and what Image Integration Lite resolves Auto to.

#pragma once

#include "AfterNightProcessesExport.h"

#include "FrameType.h"

#include <QString>

#include <optional>

/// The linear fit's thresholds, in sigmas below and above the fitted line, which it is recommended and opens at.
inline constexpr double kRecommendedLinearFitLow = 5.0;
inline constexpr double kRecommendedLinearFitHigh = 4.0;

/// The rejection a stack is recommended, and the thresholds the method reads when it reads any.
struct RecommendedRejection
{
    /// The method, as the stacking settings name it.
    QString method;

    /// The low threshold - a sigma, a fraction clipped or the largest share of outliers, as the method reads it -
    /// and none for a method that reads none.
    std::optional<double> low;

    /// The high threshold, read as the low one is.
    std::optional<double> high;
};

/// The sigma a sigma-based rejection of a stack is recommended: 3 below ten frames, tighter as frames are added,
/// held to 2 to 3.5 and rounded to tenths.
/// @param frameCount the frames the stack holds.
/// @param base the sigma one frame would take: 3.5, and 3.8 for flats.
[[nodiscard]] AFTERNIGHTPROCESSES_API double recommendedRejectionSigma(int frameCount, double base = 3.5);

/// The rejection a stack of a frame type is recommended by how many frames it holds: none for calibration frames below
/// eight, where the statistics are too thin; sigma clipping, then winsorized for biases and darks from twenty; and for
/// lights percentile below eight, then sigma clipping, winsorized from fifteen, linear fit from twenty-five and GESDT
/// from forty, each with the engine's thresholds where they are defaults.
/// @param type the frames' type.
/// @param frameCount the frames the stack holds.
[[nodiscard]] AFTERNIGHTPROCESSES_API RecommendedRejection recommendedRejection(FrameType type, int frameCount);
