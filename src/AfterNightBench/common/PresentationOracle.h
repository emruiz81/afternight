// Engine-independent display presentation definition and complete-output qualification.
//
// **The automatic stretch is derived from Siril's.** The transfers here restate the automatic stretch of Siril
// (https://gitlab.com/free-astro/siril, `find_linked_midtones_balance` and `find_unlinked_midtones_balance` of
// `siril/src/filters/mtf.c` at commit 72503e4be1b1cc355272fc61da2f1cb603d0c47d), whose file states
// `Copyright (C) 2005-2011 Francois Meyer (dulle at free.fr)` and
// `Copyright (C) 2012-2024 team free-astro (see more in AUTHORS file)` under the GNU General Public License,
// version 3 or any later version; this file is part of that derived work and is distributed under the same
// licence. The shadow point a number of normalized deviations from the median, a deviation of zero taken as 0.001,
// the mirror about the highlights only when every channel's median is above one half, the linked transfer's mean
// over the channels and the balance that sends the median to the target are Siril's; the exact statistics, the
// evaluation in long double and the output checks are AfterNight's. The provenance note is
// `docs/dev/GENERALIZED_HYPERBOLIC_STRETCH_PROVENANCE.md`.

// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "Results.h"
#include "Scenario.h"

#include <cstdint>
#include <span>
#include <vector>

namespace an::bench
{

/// One channel's exact location: the median of its samples and the median of their absolute deviations from it,
/// each the mean of the two middle values for an even count.
struct PresentationLocation
{
    double median = 0.0;
    double deviation = 0.0;
};

/// One channel's midtones transfer.
struct PresentationTransfer
{
    long double midtones = 0.5L;
    long double shadows = 0.0L;
    long double highlights = 1.0L;
};

/// The exact location of a channel's samples, each held to the unit interval first, as a display reads them.
[[nodiscard]] PresentationLocation presentationLocation(std::span<const float> samples);

/// The unlinked automatic stretch, as Siril defines it: per channel, a shadow point `clipping` normalized
/// deviations from the median, no lower than zero, and the balance that maps the median's height above it to
/// `target` - or, when every channel's median is above one half, the mirror of that about the highlights. The
/// normalized deviation is the median absolute deviation over the inverse normal distribution at three quarters,
/// and a zero deviation counts as one thousandth.
[[nodiscard]] std::vector<PresentationTransfer>
unlinkedPresentationTransfers(std::span<const PresentationLocation> locations, double clipping, double target);

/// The midtones transfer, written from its definition.
[[nodiscard]] long double presentationTransfer(long double value, const PresentationTransfer& transfer);

/// A display byte: the value held to the unit interval, times 255, rounded to nearest with ties to even.
[[nodiscard]] std::uint8_t presentationByte(long double value);

/// True for the presentation rows.
[[nodiscard]] bool requiresPresentationOracle(const ScenarioSpec& scenario);

/// Holds an automatic stretch's packed output to the definition: planar Float32 input, four bytes a pixel in red,
/// green, blue and alpha order. Sets the correctness metric to the largest difference in codes, and counts the
/// samples that differ and the alpha bytes that are not opaque.
void checkPresentationAutostretchOutput(std::span<const float> planarInput, std::uint32_t width, std::uint32_t height,
                                        std::span<const std::uint8_t> rgba, ResultRecord& result);

/// Holds a subsampled linear output to the definition: every `factor`-th sample of every `factor`-th row of a
/// sixteen-bit frame, as its fraction of full scale in bytes. Sets the correctness metric to the largest difference in
/// codes.
void checkPresentationSubsampledOutput(std::span<const std::uint16_t> input, std::uint32_t width, std::uint32_t height,
                                       std::uint32_t factor, std::span<const std::uint8_t> output,
                                       ResultRecord& result);

} // namespace an::bench
