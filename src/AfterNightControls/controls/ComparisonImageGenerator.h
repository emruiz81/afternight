// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// How far apart two images are, sample by sample, computed by the engine: the comparison's difference image, and its
/// measurement channel by channel.
///
/// The engine's image difference reads each sample as the number its domain says it is and writes Float32 in the
/// images' common domain, so two identical images differ by zero everywhere, signed ones included. A measurement reads
/// that difference with the engine's basic statistics, one channel at a time, over the samples it holds a number for.
#pragma once

#include "AfterNightControlsExport.h"

#include <AfterNightConsumerRuntime/EngineSession.h>
#include <AfterNightConsumerRuntime/ImageAsset.h>

#include <AfterNightEngine/Core/Result.h>
#include <AfterNightEngine/Image/ChannelSemantics.h>

#include <cstdint>
#include <stop_token>
#include <vector>

namespace an::ui
{

enum class ComparisonMode
{
    None,
    Overlay,
    Difference
};

struct ComparisonDifferenceOptions
{
    /// One channel, the mean of every channel's absolute difference, rather than one difference per channel.
    bool grayscale = false;

    /// What every difference is multiplied by, so that a small one can be seen: finite and above zero.
    double gain = 1.0;
};

/// How far apart one channel of two images is, over the samples both hold a number for.
struct ChannelDifference
{
    /// The mean of the absolute differences.
    double meanAbsolute = 0.0;

    /// The square root of the mean of the squared differences.
    double rootMeanSquare = 0.0;

    /// The largest absolute difference.
    double largest = 0.0;

    /// How many samples were compared.
    std::uint64_t samples = 0u;
};

/// How far apart two images are, channel by channel, in their common numeric domain.
struct DifferenceMeasurement
{
    /// Each channel's figures, in the images' channel order.
    std::vector<ChannelDifference> channels;

    /// What the figures are numbers of: a fraction of full scale in a normalized domain, the sensor's code in a raw
    /// one.
    an::NumericDomain domain = an::NumericDomain::NormalizedLinear;

    /// Whether no sample compared differs, in any channel.
    [[nodiscard]] AFTERNIGHTCONTROLS_API bool identical() const noexcept;
};

/// Builds the difference of two images of one extent, schema and domain as a new Float32 asset of the session. A
/// sample is written where both images' samples are valid; one that is not is left not a number, and the result reads
/// such a sample as invalid.
///
/// @param session the process's session.
/// @param left one image.
/// @param right the other.
/// @param options what is measured, and the gain.
/// @param stop the request's stop.
/// @return the difference; `ErrorCode::Cancelled` when stopped; `ErrorCode::InvalidArgument` for a gain that is not
///         finite and above zero; or what the engine refused - two images of different extents, schemas or domains
///         among it.
[[nodiscard]] AFTERNIGHTCONTROLS_API an::Result<an::consumer::ImageAsset>
buildDifferenceImage(const an::consumer::EngineSession& session, const an::consumer::ImageAsset& left,
                     const an::consumer::ImageAsset& right, const ComparisonDifferenceOptions& options,
                     std::stop_token stop);

/// Measures how far apart two images of one extent, schema and domain are: each channel's mean absolute difference,
/// root mean square difference and largest difference, over the samples where both images hold a valid number. A
/// channel with no such sample measures nothing, with a count of zero.
///
/// @param session the process's session.
/// @param left one image.
/// @param right the other.
/// @param stop the request's stop.
/// @return the figures; `ErrorCode::Cancelled` when stopped; or what the engine refused, as `buildDifferenceImage`
///         says.
[[nodiscard]] AFTERNIGHTCONTROLS_API an::Result<DifferenceMeasurement>
measureImageDifference(const an::consumer::EngineSession& session, const an::consumer::ImageAsset& left,
                       const an::consumer::ImageAsset& right, std::stop_token stop);

} // namespace an::ui
