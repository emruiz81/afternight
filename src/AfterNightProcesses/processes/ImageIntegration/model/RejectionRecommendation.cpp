// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "RejectionRecommendation.h"

#include <AfterNightEngine/Algorithms/Stacking/StackRejectionParameters.h>

#include <algorithm>
#include <cmath>

namespace
{

/// Below this many frames a calibration stack takes no rejection, and a light stack the percentile clip, which needs no
/// estimate of a spread.
constexpr int kMinFramesForRejection = 8;

/// From this many biases or darks the rejection is winsorized.
constexpr int kMinCalibrationFramesForWinsorized = 20;

/// The light stacks' tiers: winsorized, linear fit and GESDT from these many frames.
constexpr int kMinLightFramesForWinsorized = 15;
constexpr int kMinLightFramesForLinearFit = 25;
constexpr int kMinLightFramesForGesdt = 40;

/// The base sigma of a flat stack, wider than the others' so a vignetting gradient is not clipped.
constexpr double kFlatSigmaBase = 3.8;

/// A sigma-based method and its sigma on both sides.
[[nodiscard]] RecommendedRejection sigmaBased(const char* method, const double sigma)
{
    return RecommendedRejection{.method = QString::fromLatin1(method), .low = sigma, .high = sigma};
}

} // namespace

double recommendedRejectionSigma(const int frameCount, const double base)
{
    if (frameCount < 10)
    {
        return 3.0;
    }
    const double sigma = base - 0.5 * std::log10(static_cast<double>(frameCount));
    return std::clamp(std::round(sigma * 10.0) / 10.0, 2.0, 3.5);
}

RecommendedRejection recommendedRejection(const FrameType type, const int frameCount)
{
    switch (type)
    {
    case FrameType::Bias:
    case FrameType::Dark:
        if (frameCount < kMinFramesForRejection)
        {
            return RecommendedRejection{.method = QStringLiteral("None")};
        }
        return sigmaBased(frameCount < kMinCalibrationFramesForWinsorized ? "Sigma Clipping"
                                                                          : "Winsorized Sigma Clipping",
                          recommendedRejectionSigma(frameCount));
    case FrameType::Flat:
        if (frameCount < kMinFramesForRejection)
        {
            return RecommendedRejection{.method = QStringLiteral("None")};
        }
        return sigmaBased("Sigma Clipping", recommendedRejectionSigma(frameCount, kFlatSigmaBase));
    case FrameType::Light:
        break;
    }
    if (frameCount < kMinFramesForRejection)
    {
        return RecommendedRejection{.method = QStringLiteral("Percentile"),
                                    .low = an::kDefaultLowMedianClipFraction,
                                    .high = an::kDefaultHighMedianClipFraction};
    }
    if (frameCount < kMinLightFramesForWinsorized)
    {
        return sigmaBased("Sigma Clipping", recommendedRejectionSigma(frameCount));
    }
    if (frameCount < kMinLightFramesForLinearFit)
    {
        return sigmaBased("Winsorized Sigma Clipping", recommendedRejectionSigma(frameCount));
    }
    if (frameCount < kMinLightFramesForGesdt)
    {
        return RecommendedRejection{
            .method = QStringLiteral("Linear Fit"), .low = kRecommendedLinearFitLow, .high = kRecommendedLinearFitHigh};
    }
    return RecommendedRejection{.method = QStringLiteral("GESDT"),
                                .low = an::kDefaultGesdtOutlierFraction,
                                .high = an::kDefaultGesdtSignificance};
}
