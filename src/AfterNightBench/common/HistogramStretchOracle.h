// Engine-independent histogram stretch definition and complete-output qualification.
//
// **Derived from the GeneralisedHyperbolicStretch script.** The curve here restates the histogram transformation of
// GeneralisedHyperbolicStretch 2.2.9, a PixInsight script by Mike Cranfield with equations by David Payne
// (https://github.com/mikec1485/GHS, `lib/GHSStretch.js` at commit 9a2604c33d4271f366ecef588863bace60c01049),
// which states `Copyright (C) 2021-2024 Mike Cranfield`, its library files `Copyright (C) 2022-2024  Mike Cranfield`,
// under the GNU General Public License, version 3 of the License, with no later version; this file is part of that
// derived work and is distributed under the same licence. The curve - the midtones transfer of balance
// 1 / (2 (amount + 1)) on the distance from the symmetry point, mirrored below it, continued by its tangents past the
// protection points and normalized over the unit interval - is the script's. Its form as the primitive
// t / (1 + 2 amount |t|) and the inverse of that form, the evaluation in long double and the output checks are
// AfterNight's. The provenance note is `docs/dev/GENERALIZED_HYPERBOLIC_STRETCH_PROVENANCE.md`.

// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "Results.h"
#include "StretchScenarios.h"

#include <span>

namespace an::bench
{
/// The normalized primitive t/(1 + 2*amount*abs(t)), with tangent extensions at
/// the protection points. No engine coefficients or evaluator are used.
class HistogramStretchOracle
{
public:
    /// Borrow no state; Float32 settings are widened before any arithmetic.
    explicit HistogramStretchOracle(const StretchSettings& settings);
    /// Evaluate the normalized, clamped forward curve in long double.
    [[nodiscard]] long double forward(long double value) const;
    /// Invert the primitive or its tangent, then clamp to the unit interval.
    [[nodiscard]] long double inverse(long double value) const;
    /// Global Lipschitz bound of the normalized forward curve.
    [[nodiscard]] long double maximumSlope() const;

private:
    /// Unnormalized primitive, extended by its boundary tangents.
    [[nodiscard]] long double primitive(long double value) const;
    /// Slope of the unextended primitive at a protection point.
    [[nodiscard]] long double slope(long double value) const;
    long double m_k;
    long double m_symmetry;
    long double m_low;
    long double m_high;
    long double m_origin;
    long double m_extent;
    /// The extended primitive and its tangent slope at each protection point, which every
    /// inverse compares against; evaluated once rather than per sample.
    long double m_lowPrimitive;
    long double m_highPrimitive;
    long double m_lowSlope;
    long double m_highSlope;
};

/// True for either direction of the histogram family, independent of its row name.
[[nodiscard]] bool requiresHistogramStretchOracle(const ScenarioSpec& scenario);
/// Visit every sample outside timing, using constant auxiliary storage. Reports numerical
/// error plus range, endpoint, adjacent ordering and inverse-roundtrip invariants separately.
void checkHistogramStretchOutput(const StretchSettings& settings, std::span<const float> input,
                                 std::span<const float> output, ResultRecord& result);
/// Require complete evidence: every counter the check writes, inside the family's numerical tier.
[[nodiscard]] bool histogramStretchEvidenceValid(const ScenarioSpec& scenario, const ResultRecord& result);
} // namespace an::bench
