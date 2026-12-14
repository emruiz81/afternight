// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// Bounded records and text conversion for persisted star profiles.
///
/// A frame's detected stars are persisted as a JSON document: the fitted point-spread functions,
/// photometry and catalogue associations of the profiler that fits them. This header carries every
/// field the schema persists as a typed record, so a consumer can read, change and write a profile
/// without the JSON library and without losing a field. `IO/StarProfileFile.h` reads and publishes
/// such documents as files; this header is the text half.
///
/// **The schema comes from the document, not the file name.** A document states its schema by the
/// integer `version` of its `stars_profile` object, 2, and names no `engine`: a document of an
/// earlier star profiler names the one that wrote it, and `parseStarProfileDocument` refuses it, as
/// it refuses any other version and a document missing any parameter or frame-level field.
///
/// **Every input is bounded.** `StarProfileReadLimits` caps the document's bytes, the star count
/// and each string, on read and on write, so a crafted document is refused as
/// `ErrorCode::LimitExceeded` rather than becoming an allocation. The JSON library's values and
/// exceptions never cross this header.

#pragma once

#include <AfterNightEngine/Core/Api.h>
#include <AfterNightEngine/Core/Result.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace an
{

/// The analytic profile name a document stores.
///
/// A document whose spelling is none of the three reads as `Gaussian`.
enum class PersistedPsfModel : std::uint8_t
{
    /// `"gaussian"`.
    Gaussian = 0u,

    /// `"moffat_bfree"`.
    MoffatFreeBeta = 1u,

    /// `"moffat_bfixed"`.
    MoffatFixedBeta = 2u
};

/// Detection inputs a document stores.
struct StarProfileParameters
{
    /// Half-width of the candidate box, in pixels.
    std::int32_t radius = 5;

    /// Detection-noise multiplier.
    double sigma = 1.0;

    /// Minimum accepted fitted roundness.
    double roundness = 0.5;

    /// Focal length used for angular widths, in millimetres.
    double focalLength = 0.0;

    /// Pixel pitch used for angular widths, in micrometres.
    double pixelSizeX = 0.0;

    /// The profiler's fit-convergence multiplier.
    std::int32_t convergence = 1;

    /// Whether the profiler's optional fit refusals were relaxed.
    bool relaxChecks = false;

    /// Analytic profile fitted to candidates.
    PersistedPsfModel profile = PersistedPsfModel::Gaussian;

    /// Smallest accepted Moffat exponent.
    double minimumBeta = 1.5;

    /// Smallest accepted fitted amplitude.
    double minimumAmplitude = 0.0;

    /// Largest accepted fitted amplitude; zero keeps the profiler's automatic ceiling.
    double maximumAmplitude = 0.0;

    /// Largest accepted roundness parameter.
    double maximumRoundness = 1.0;
};

/// Frame figures a document stores.
struct StarProfileGlobal
{
    /// Median fitted full width, in pixels.
    double fullWidth = 0.0;

    /// Median fitted roundness.
    double roundness = 0.0;

    /// The profiler's frame-quality figure.
    double quality = 0.0;

    /// Median star signal-to-noise.
    double signalToNoise = 0.0;

    /// Detection-channel background.
    double background = 0.0;

    /// Detection-channel background noise.
    double backgroundNoise = 0.0;

    /// Detection-channel median absolute deviation.
    double medianAbsoluteDeviation = 0.0;

    /// Detection-channel robust scale.
    double robustScale = 0.0;

    /// Calibrated Gaia G zero point.
    double zeroPointG = 0.0;

    /// Uncertainty of `zeroPointG`.
    double zeroPointError = 0.0;

    /// Number of stars associated with catalogue records.
    std::uint64_t catalogMatchedCount = 0u;

    /// Faintest reliable calibrated magnitude.
    double limitingMagnitude = 0.0;

    /// Number of source channels the profile reports; the arrays below retain the first three.
    std::uint32_t channelCount = 1u;

    /// Per-channel background noise in R/mono, G, B order.
    std::array<double, 3u> channelBackgroundNoise{};

    /// Per-channel median absolute deviation in R/mono, G, B order.
    std::array<double, 3u> channelMedianAbsoluteDeviation{};

    /// Per-channel robust scale in R/mono, G, B order.
    std::array<double, 3u> channelRobustScale{};
};

/// Fitted parameters stored for one star.
struct StarProfilePsf
{
    /// Local background, stored as `B`.
    double background = 0.0;

    /// Fitted amplitude, stored as `A`.
    double amplitude = 0.0;

    /// Horizontal centre inside the fitted box.
    double centreX = 0.0;

    /// Vertical centre inside the fitted box.
    double centreY = 0.0;

    /// Major-axis fitted scale, in pixels.
    double scaleX = 0.0;

    /// Minor-axis fitted scale, in pixels.
    double scaleY = 0.0;

    /// Major-axis full width, in pixels.
    double fullWidthX = 0.0;

    /// Minor-axis full width, in pixels.
    double fullWidthY = 0.0;

    /// Major-axis full width, in arcseconds.
    double fullWidthXArcseconds = 0.0;

    /// Minor-axis full width, in arcseconds.
    double fullWidthYArcseconds = 0.0;

    /// Major-axis angle in degrees.
    double angle = 0.0;

    /// Root mean square of the fitted residual.
    double residualRootMeanSquare = 0.0;

    /// Saturation level in the source numeric domain.
    double saturation = 0.0;

    /// Half-width of the fitted box, in pixels.
    std::int32_t boxRadius = 0;

    /// Whether the star contained saturated samples.
    bool saturated = false;

    /// Fitted or held Moffat exponent.
    double beta = 0.0;

    /// Analytic profile fitted to the star.
    PersistedPsfModel profile = PersistedPsfModel::Gaussian;
};

/// Image position stored for one star.
struct StarProfilePosition
{
    /// Horizontal source position, in pixels.
    double x = 0.0;

    /// Vertical source position, in pixels.
    double y = 0.0;
};

/// Photometry stored for one star.
struct StarProfilePhotometry
{
    /// Instrumental magnitude.
    double magnitude = 0.0;

    /// Instrumental background magnitude.
    double backgroundMagnitude = 0.0;

    /// Uncertainty of `magnitude`.
    double magnitudeError = 0.0;

    /// Uncertainty of `backgroundMagnitude`.
    double backgroundMagnitudeError = 0.0;

    /// Signal-to-noise ratio.
    double signalToNoise = 0.0;

    /// Whether the photometry passed the profiler's checks.
    bool valid = false;

    /// The profiler's B-V colour index.
    double colorIndexBv = 0.0;
};

/// Relative fit uncertainties stored for one star.
struct StarProfileUncertainty
{
    /// Background uncertainty.
    double background = 0.0;

    /// Amplitude uncertainty.
    double amplitude = 0.0;

    /// Horizontal-centre uncertainty.
    double centreX = 0.0;

    /// Vertical-centre uncertainty.
    double centreY = 0.0;

    /// Major-scale uncertainty.
    double scaleX = 0.0;

    /// Minor-scale uncertainty.
    double scaleY = 0.0;

    /// Angle uncertainty.
    double angle = 0.0;

    /// Moffat-exponent uncertainty.
    double beta = 0.0;
};

/// Astrometry and catalogue association stored for one star.
struct StarProfileAstrometry
{
    /// Source channel index.
    std::int32_t channel = 0;

    /// Coordinate-unit spelling, bounded by `StarProfileReadLimits::maximumStringBytes` on input.
    std::string units = "px";

    /// Right ascension in degrees.
    double rightAscension = 0.0;

    /// Declination in degrees.
    double declination = 0.0;

    /// Whether the world coordinates are present.
    bool hasWorldCoordinates = false;

    /// Catalogue identifier, bounded by `StarProfileReadLimits::maximumStringBytes` on input.
    std::string catalogId{};

    /// Catalogue Gaia G magnitude.
    double catalogMagnitudeG = 0.0;

    /// Catalogue Gaia BP magnitude.
    double catalogMagnitudeBp = 0.0;

    /// Catalogue Gaia RP magnitude.
    double catalogMagnitudeRp = 0.0;

    /// Catalogue BP-RP colour index.
    double colorIndexBpRp = 0.0;

    /// Angular association distance, in arcseconds.
    double matchSeparationArcseconds = 0.0;

    /// Whether the catalogue association is present.
    bool hasCatalogMatch = false;
};

/// Derived figures stored for one star.
struct StarProfileMetrics
{
    /// Fitted-axis roundness.
    double roundness = 0.0;

    /// The profiler's circularity figure.
    double circularity = 0.0;

    /// Mean fitted full width, in pixels.
    double fullWidth = 0.0;
};

/// One complete star record.
struct StarProfileStar
{
    /// Caller-visible name, bounded by `StarProfileReadLimits::maximumStringBytes` on input.
    std::string name{};

    /// Fitted distribution.
    StarProfilePsf psf{};

    /// Source position.
    StarProfilePosition position{};

    /// Photometric figures.
    StarProfilePhotometry photometry{};

    /// Fit uncertainties.
    StarProfileUncertainty uncertainty{};

    /// World position and catalogue association.
    StarProfileAstrometry astrometry{};

    /// Derived shape figures.
    StarProfileMetrics metrics{};
};

/// A complete profile document.
struct StarProfileDocument
{
    /// Detection inputs that produced the record.
    StarProfileParameters parameters{};

    /// Frame-level figures.
    StarProfileGlobal global{};

    /// Whether a consumer changed the star list after detection.
    ///
    /// The schema has no member for it, so a read defaults it to false and a write cannot
    /// persist true.
    bool manuallyEdited = false;

    /// Stars in persisted order; bounded by `StarProfileReadLimits::maximumStars` on input.
    std::vector<StarProfileStar> stars{};
};

/// Resource bounds applied before and during profile import.
struct StarProfileReadLimits
{
    /// Largest input document, in bytes.
    std::uint64_t maximumFileBytes = 64u * 1024u * 1024u;

    /// Largest accepted star array.
    std::uint32_t maximumStars = 1000000u;

    /// Largest accepted name, unit or catalogue identifier, in UTF-8 bytes.
    std::uint32_t maximumStringBytes = 4096u;
};

/// Parses and validates one profile document.
///
/// The document is one JSON object holding a `stars_profile` object whose integer `version` is 2 and
/// which names no `engine`. The byte bound is checked before the text is parsed, the star bound
/// before the star array is reserved, and each string's bound as it is read. The external JSON value
/// and exceptions stay inside the implementation adapter.
///
/// @param text borrowed UTF-8 JSON document.
/// @param limits input bounds; every one must be positive.
/// @return the typed record; `ErrorCode::InvalidArgument` for a zero limit;
///         `ErrorCode::LimitExceeded` when the document, the star array or a string exceeds its
///         bound, carrying the size and the bound; `ErrorCode::InvalidData` for text that is not
///         JSON, a missing `stars_profile`, `params` or `global` object, a missing parameter or
///         frame-level field, or a member of the wrong type; `ErrorCode::Unsupported` for any other
///         `version`, or for a document that names an `engine`, as an earlier profiler's does; or a
///         translated allocation failure.
[[nodiscard]] AFTERNIGHTENGINE_API Result<StarProfileDocument>
parseStarProfileDocument(std::string_view text, const StarProfileReadLimits& limits = {});

/// Serializes one profile document.
///
/// The schema does not persist `StarProfileDocument::manuallyEdited`, which it has no member for.
/// The external JSON value and exceptions stay inside the implementation adapter.
///
/// @param profile the record to write; borrowed for the call.
/// @param limits output bounds, applied to the star count, each string and the finished text; every
///        one must be positive.
/// @return JSON text; `ErrorCode::InvalidArgument` for a zero limit, a PSF model outside its
///         enumeration or a string that is not UTF-8; `ErrorCode::LimitExceeded` when the star
///         array, a string or the finished text exceeds its bound; or a translated allocation
///         failure.
[[nodiscard]] AFTERNIGHTENGINE_API Result<std::string>
writeStarProfileDocument(const StarProfileDocument& profile, const StarProfileReadLimits& limits = {});

} // namespace an
