// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The detector the star profiler runs, the catalog enrichment of its stars, the figures its table shows and orders by,
/// and the documents it writes and reads.

#include "stdafx.hpp"

#include "processes/StarProfilerSupport.h"

#include "app/GaiaCatalogSource.h"
#include "processes/MaskProcessUtils.h"
#include "processes/PointwiseProcessUtils.h"
#include "processes/StarProfileStars.h"

#include <AfterNightConsumerRuntime/ImageAsset.h>

#include <AfterNightEngine/Algorithms/Photometry/PhotometricCalibration.h>
#include <AfterNightEngine/Core/ErrorCode.h>
#include <AfterNightEngine/Image/Image.h>
#include <AfterNightEngine/Runtime/EngineContext.h>
#include <AfterNightEngine/Runtime/ExecutionContext.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace
{

using an::ui::processes::ProfilerColumn;
using an::ui::processes::StarEnrichment;
using an::ui::processes::StarEnrichmentTable;

[[nodiscard]] an::Status refusal(an::ErrorCode code, std::string message)
{
    return an::Status::failure(code, an::StatusDetail{.message = std::move(message)});
}

/// The description a star search reads its samples under: the image's, restated in the working representation and in
/// the normalized linear domain every image is measured in.
[[nodiscard]] an::Result<an::ImageDescriptor> searchDescription(const an::ImageDescriptor& described,
                                                                const an::SampleType working)
{
    const an::Result<an::ImageDescriptor> restated = an::describeSamplesAs(described, working);
    if (!restated.hasValue())
    {
        return restated.status();
    }
    an::ImageDescriptorRequest request = restated->toRequest();
    request.numericDomain = an::NumericDomain::NormalizedLinear;
    if (const std::optional<an::ImageDescriptor> linear = an::ImageDescriptor::create(request); linear.has_value())
    {
        return *linear;
    }
    // A colour space that has no linear form is not one a search for stars reads.
    request.colorSpace = an::ColorSpace::Unspecified;
    if (const std::optional<an::ImageDescriptor> linear = an::ImageDescriptor::create(request); linear.has_value())
    {
        return *linear;
    }
    return refusal(an::ErrorCode::InvalidArgument, "the image cannot be described for a star search");
}

/// The engine's ordering key for a column, or nothing for a column a catalog gives.
[[nodiscard]] std::optional<an::StarSortKey> engineKeyOf(const ProfilerColumn column) noexcept
{
    switch (column)
    {
    case ProfilerColumn::X:
        return an::StarSortKey::PositionX;
    case ProfilerColumn::Y:
        return an::StarSortKey::PositionY;
    case ProfilerColumn::Magnitude:
        return an::StarSortKey::InstrumentalMagnitude;
    case ProfilerColumn::FullWidthX:
        return an::StarSortKey::FullWidthX;
    case ProfilerColumn::FullWidthY:
        return an::StarSortKey::FullWidthY;
    case ProfilerColumn::Angle:
        return an::StarSortKey::Angle;
    case ProfilerColumn::Background:
        return an::StarSortKey::Background;
    case ProfilerColumn::Amplitude:
        return an::StarSortKey::Amplitude;
    case ProfilerColumn::Beta:
        return an::StarSortKey::Beta;
    case ProfilerColumn::Ratio:
        return an::StarSortKey::Roundness;
    case ProfilerColumn::ResidualRootMeanSquare:
        return an::StarSortKey::ResidualRootMeanSquare;
    case ProfilerColumn::FullWidth:
        return an::StarSortKey::MeanFullWidth;
    case ProfilerColumn::Circularity:
        return an::StarSortKey::Circularity;
    case ProfilerColumn::RightAscension:
    case ProfilerColumn::Declination:
    default:
        return std::nullopt;
    }
}

/// Orders a list by a figure, stably; a star without the figure comes after the others ascending and before them
/// descending.
template <typename FigureT> void orderByFigure(an::ui::StarList& stars, const bool descending, FigureT figure)
{
    std::stable_sort(stars.begin(), stars.end(),
                     [&figure, descending](const an::DetectedStar& left, const an::DetectedStar& right) {
                         const std::optional<double> a = figure(left);
                         const std::optional<double> b = figure(right);
                         if (!a.has_value() || !b.has_value())
                         {
                             // Absent last ascending, absent first descending: the same rule in both directions.
                             return descending ? (!a.has_value() && b.has_value()) : (a.has_value() && !b.has_value());
                         }
                         return descending ? *a > *b : *a < *b;
                     });
}

/// Orders a list by an engine key, falling back to a figure when the engine refuses.
void orderByEngineKey(an::ui::StarList& stars, const an::StarSortKey key, const bool descending)
{
    const an::Status sorted =
        an::sortStars(stars, key, descending ? an::StarSortDirection::Descending : an::StarSortDirection::Ascending);
    if (sorted.failed())
    {
        LOG_WARNING("Star profiler: the stars could not be ordered by {}: {}", an::starSortKeyName(key),
                    sorted.message());
    }
}

[[nodiscard]] an::PersistedPsfModel persistedModelOf(const an::PsfModel model) noexcept
{
    switch (model)
    {
    case an::PsfModel::MoffatFreeBeta:
        return an::PersistedPsfModel::MoffatFreeBeta;
    case an::PsfModel::MoffatFixedBeta:
        return an::PersistedPsfModel::MoffatFixedBeta;
    case an::PsfModel::Gaussian:
    default:
        return an::PersistedPsfModel::Gaussian;
    }
}

} // namespace

namespace an::ui::processes
{

// ---- What the dialog asks for.

an::StarDetectionRequest profilerDetection(const ProfilerSettings& settings) noexcept
{
    an::StarDetectionRequest request;
    request.searchRadius = static_cast<std::uint32_t>((std::max)(settings.radius, 1));
    request.noiseSigma = settings.sigma;
    request.minimumRoundness = settings.roundness;
    request.maximumRoundness = settings.roundnessRange ? settings.maximumRoundness : 1.0;
    request.model = settings.moffat ? an::PsfModel::MoffatFreeBeta : an::PsfModel::Gaussian;
    request.minimumBeta = settings.minimumBeta;
    // Both bounds zero is no amplitude window, the rule for an unchecked range.
    request.minimumAmplitude = settings.amplitudeRange ? settings.minimumAmplitude : 0.0;
    request.maximumAmplitude = settings.amplitudeRange ? settings.maximumAmplitude : 0.0;
    request.convergence = static_cast<std::uint32_t>((std::max)(settings.convergence, 1));
    request.relaxedChecks = settings.relaxChecks;
    return request;
}

// ---- A detection.

an::Result<ProfileDetection> detectProfileStars(const an::ui::ExecutionScope& scope,
                                                const an::ui::ProcessSource& source,
                                                const an::StarDetectionRequest& request, const bool useLightness)
{
    const std::optional<an::ImageDescriptor> described = source.descriptor();
    if (!described.has_value())
    {
        return refusal(an::ErrorCode::NotInitialized, "the image holds nothing");
    }
    const an::EngineContext& engine = scope.engine();
    const bool colour = process_utils::describesColourImage(*described);
    const bool lightness = useLightness && colour;
    std::optional<an::consumer::ImageAsset> lightnessImage;
    std::optional<an::consumer::AssetReadLease> lightnessLease;
    an::Result<process_utils::NormalizedCopy> searched =
        refusal(an::ErrorCode::NotInitialized, "nothing was read for the search");
    if (lightness)
    {
        an::Result<an::consumer::ImageAsset> extracted = process_utils::extractLightness(scope, source);
        if (!extracted.hasValue())
        {
            return extracted.status();
        }
        lightnessImage.emplace(std::move(*extracted));
        an::Result<an::consumer::AssetReadLease> lease = lightnessImage->read();
        if (!lease.hasValue())
        {
            return lease.status();
        }
        lightnessLease.emplace(std::move(*lease));
        searched = process_utils::normalizedCopyOf(scope, an::ui::ProcessSource::of(*lightnessLease));
    }
    else
    {
        searched = process_utils::normalizedCopyOf(scope, source);
    }
    if (!searched.hasValue())
    {
        return searched.status();
    }
    const process_utils::NormalizedSamples& samples = searched->samples;
    const an::Result<an::ImageDescriptor> searchDescribed =
        lightness ? process_utils::derivedImageDescriptor(*described, 1u, samples.sampleType(), engine.limits())
                  : searchDescription(*described, samples.sampleType());
    if (!searchDescribed.hasValue())
    {
        return searchDescribed.status();
    }
    // The frame view borrows its layout, so the layout it is given outlives the search.
    const an::ImageLayout searchLayout = samples.layout();
    const an::KernelValidityView validity = process_utils::skippingNonFinite(samples.validity());
    const an::Result<an::StarFrameView> frame = an::StarFrameView::create(samples.samples(), searchLayout.totalBytes(),
                                                                          searchLayout, *searchDescribed, validity);
    if (!frame.hasValue())
    {
        return frame.status();
    }
    an::StarDetectionRequest asked = request;
    asked.fullScale = 1.0;
    const std::uint32_t channel = colour && !lightness ? 1u : 0u;
    const an::Result<an::StarDetectionPlan> plan =
        an::planStarDetection(asked, *searchDescribed, searchLayout, channel);
    if (!plan.hasValue())
    {
        return plan.status();
    }
    an::StarDetectionResult detected;
    if (an::Status found = an::detectStars(scope.execution(), *frame, *plan, detected); found.failed())
    {
        return found;
    }
    ProfileDetection result;
    result.stars = std::move(detected.stars);
    result.summary = detected.summary;
    result.report = detected.report;
    result.channelCount = described->extent().channelCount();
    return result;
}

// ---- What a catalog adds.

an::Result<ProfileEnrichment> enrichProfileStars(const an::ExecutionContext& execution,
                                                 const std::span<const an::DetectedStar> stars,
                                                 const an::WcsSolution& solution,
                                                 const ProfileEnrichmentRequest& request)
{
    ProfileEnrichment enrichment;
    enrichment.stars.resize(stars.size());
    for (std::size_t index = 0u; index < stars.size(); ++index)
    {
        if (an::Status checked = execution.checkCancellation(); checked.failed())
        {
            return checked;
        }
        // The star's position is an engine pixel coordinate, which is what the solution projects: nothing is shifted.
        const an::Result<an::SkyCoordinate> direction =
            solution.pixelToWorld({.x = stars[index].positionX, .y = stars[index].positionY});
        if (direction.hasValue())
        {
            enrichment.stars[index].direction = *direction;
            ++enrichment.placedCount;
        }
    }
    if (request.catalogDirectory.isEmpty() || stars.empty())
    {
        return enrichment;
    }

    const auto failed = [&enrichment](an::Status status) -> an::Result<ProfileEnrichment> {
        if (status.code() == an::ErrorCode::Cancelled || status.code() == an::ErrorCode::DeadlineExceeded)
        {
            return status;
        }
        enrichment.catalogFailure = std::move(status);
        return std::move(enrichment);
    };
    const an::Result<an::SkyCoordinate> center = solution.fieldCenter();
    if (!center.hasValue())
    {
        return failed(center.status());
    }
    const an::Result<double> radius = solution.queryRadiusDegrees(request.matchRadiusArcseconds);
    if (!radius.hasValue())
    {
        return failed(radius.status());
    }
    an::Result<an::ui::GaiaCatalogSource> catalog =
        an::ui::GaiaCatalogSource::open(execution, request.catalogDirectory);
    if (!catalog.hasValue())
    {
        return failed(catalog.status());
    }
    an::Result<an::ui::GaiaPhotometricRegion> region =
        catalog->regionWithColors(execution, *center, *radius, request.observationEpochYear, request.magnitudeLimit);
    if (!region.hasValue())
    {
        // A field whose cone holds no catalog star matches nothing; that is an answer, not a failure.
        if (region.status().code() == an::ErrorCode::EmptySelection)
        {
            return enrichment;
        }
        return failed(region.status());
    }

    an::PhotometricCrossMatchRequest matching;
    matching.match.matchRadiusArcseconds = request.matchRadiusArcseconds;
    matching.match.magnitudeLimit = request.magnitudeLimit;
    // The zero point reads each star's box sum back from its instrumental magnitude.
    matching.fluxEstimator = an::StarFluxEstimator::BoxSum;
    an::Result<an::PhotometricCrossMatchResult> matched =
        an::crossMatchDetectedStars(execution, solution, stars, region->catalog, matching);
    if (!matched.hasValue())
    {
        return failed(matched.status());
    }
    for (const an::CatalogMatch& match : matched->matches.matches)
    {
        const an::CatalogEntry* entry = region->catalog.entry(match.entryIndex);
        if (entry == nullptr || match.sourceIndex >= enrichment.stars.size())
        {
            continue;
        }
        StarCatalogMatch found;
        found.identifier = entry->identifier;
        found.magnitudeG = entry->magnitude.value_or(0.0);
        if (match.entryIndex < region->colorIndexBpMinusRp.size())
        {
            found.colorIndexBpMinusRp = region->colorIndexBpMinusRp[match.entryIndex];
        }
        found.separationArcseconds = match.separationArcseconds;
        enrichment.stars[match.sourceIndex].match = std::move(found);
        ++enrichment.figures.matchedCount;
    }
    enrichment.figures.limitingMagnitude = matched->matches.faintestMatchedMagnitude;
    if (!matched->photometry.empty())
    {
        const an::Result<an::ZeroPointFitResult> zeroPoint =
            an::fitPhotometricZeroPoint(execution, matched->photometry);
        if (zeroPoint.hasValue())
        {
            enrichment.figures.zeroPointG = zeroPoint->zeroPoint;
            enrichment.figures.zeroPointError = zeroPoint->zeroPointStandardUncertainty;
        }
        else if (zeroPoint.status().code() == an::ErrorCode::Cancelled ||
                 zeroPoint.status().code() == an::ErrorCode::DeadlineExceeded)
        {
            return zeroPoint.status();
        }
    }
    return enrichment;
}

StarPositionKey starPositionKey(const an::DetectedStar& star) noexcept
{
    return {star.positionX, star.positionY};
}

StarEnrichmentTable enrichmentTable(const std::span<const an::DetectedStar> stars, const ProfileEnrichment& enrichment)
{
    StarEnrichmentTable table;
    const std::size_t count = (std::min)(stars.size(), enrichment.stars.size());
    for (std::size_t index = 0u; index < count; ++index)
    {
        table.insert_or_assign(starPositionKey(stars[index]), enrichment.stars[index]);
    }
    return table;
}

const StarEnrichment* enrichmentOf(const StarEnrichmentTable& table, const an::DetectedStar& star)
{
    const auto found = table.find(starPositionKey(star));
    return found != table.end() ? &found->second : nullptr;
}

// ---- The tables.

std::optional<double> profilerFigure(const an::DetectedStar& star, const StarEnrichment* enrichment,
                                     const ProfilerColumn column) noexcept
{
    switch (column)
    {
    case ProfilerColumn::X:
        return star.positionX;
    case ProfilerColumn::Y:
        return star.positionY;
    case ProfilerColumn::Magnitude:
        return star.instrumentalMagnitude;
    case ProfilerColumn::FullWidthX:
        return star.psf.fullWidthX;
    case ProfilerColumn::FullWidthY:
        return star.psf.fullWidthY;
    case ProfilerColumn::RightAscension:
        if (enrichment != nullptr && enrichment->direction.has_value())
        {
            return enrichment->direction->rightAscensionDegrees;
        }
        return std::nullopt;
    case ProfilerColumn::Declination:
        if (enrichment != nullptr && enrichment->direction.has_value())
        {
            return enrichment->direction->declinationDegrees;
        }
        return std::nullopt;
    case ProfilerColumn::Angle:
        return star.psf.angleDegrees;
    case ProfilerColumn::Background:
        return star.psf.background;
    case ProfilerColumn::Amplitude:
        return star.psf.amplitude;
    case ProfilerColumn::Beta:
        return star.psf.beta;
    case ProfilerColumn::Ratio:
        return star.metrics.roundness;
    case ProfilerColumn::ResidualRootMeanSquare:
        return star.psf.residualRootMeanSquare;
    case ProfilerColumn::FullWidth:
        return star.metrics.meanFullWidth;
    case ProfilerColumn::Circularity:
        return star.metrics.circularity;
    default:
        return std::nullopt;
    }
}

QString figureText(const std::optional<double> figure, const int decimals)
{
    if (!figure.has_value() || !std::isfinite(*figure))
    {
        return QStringLiteral("-");
    }
    return QString::number(*figure, 'f', decimals);
}

an::ui::StarList orderedForProfiler(an::ui::StarList stars, const StarEnrichmentTable& enrichment,
                                    const ProfilerColumn column, const bool descending)
{
    if (const std::optional<an::StarSortKey> key = engineKeyOf(column); key.has_value())
    {
        orderByEngineKey(stars, *key, descending);
        return stars;
    }
    orderByFigure(stars, descending, [&enrichment, column](const an::DetectedStar& star) {
        return profilerFigure(star, enrichmentOf(enrichment, star), column);
    });
    return stars;
}

// ---- The summary.

an::Result<ProfileSummary> summarizeProfile(const an::ExecutionContext& execution,
                                            const std::span<const an::DetectedStar> stars,
                                            const StarEnrichmentTable& enrichment,
                                            const an::StarChannelStatistics& channel)
{
    const an::Result<an::StarFieldSummary> field = an::summarizeStarField(execution, stars, channel);
    if (!field.hasValue())
    {
        return field.status();
    }
    ProfileSummary summary;
    summary.field = starFieldFigures(*field);

    // Each matched star's box sum beside its entry's magnitude, as the cross-match pairs them, kept by position so the
    // fit does not depend on the list's order.
    std::vector<std::pair<StarPositionKey, an::PhotometricMatch>> matched;
    for (const an::DetectedStar& star : stars)
    {
        const StarEnrichment* const recorded = enrichmentOf(enrichment, star);
        if (recorded == nullptr || !recorded->match.has_value())
        {
            continue;
        }
        const double magnitude = recorded->match->magnitudeG;
        ++summary.catalog.matchedCount;
        summary.catalog.limitingMagnitude =
            (std::max)(summary.catalog.limitingMagnitude.value_or(magnitude), magnitude);
        if (const std::optional<double> flux = an::starInstrumentalFlux(star, an::StarFluxEstimator::BoxSum))
        {
            matched.emplace_back(starPositionKey(star),
                                 an::PhotometricMatch{.instrumentalFlux = *flux, .catalogMagnitude = magnitude});
        }
    }
    if (matched.empty())
    {
        return summary;
    }
    std::stable_sort(matched.begin(), matched.end(),
                     [](const auto& left, const auto& right) { return left.first < right.first; });
    std::vector<an::PhotometricMatch> matches;
    matches.reserve(matched.size());
    for (const auto& [key, match] : matched)
    {
        matches.push_back(match);
    }
    const an::Result<an::ZeroPointFitResult> zeroPoint = an::fitPhotometricZeroPoint(execution, matches);
    if (zeroPoint.hasValue())
    {
        summary.catalog.zeroPointG = zeroPoint->zeroPoint;
        summary.catalog.zeroPointError = zeroPoint->zeroPointStandardUncertainty;
    }
    else if (zeroPoint.status().code() == an::ErrorCode::Cancelled ||
             zeroPoint.status().code() == an::ErrorCode::DeadlineExceeded)
    {
        return zeroPoint.status();
    }
    // Matches with no light above their sky fit no zero point, which the summary then states none of.
    return summary;
}

an::StarChannelStatistics profileChannel(const an::StarProfileDocument& header) noexcept
{
    an::StarChannelStatistics channel;
    channel.background = header.global.background;
    channel.backgroundNoise = header.global.backgroundNoise;
    // The format writes an absent deviation or scale as zero, which no channel measures.
    if (header.global.medianAbsoluteDeviation > 0.0)
    {
        channel.medianAbsoluteDeviation = header.global.medianAbsoluteDeviation;
    }
    if (header.global.robustScale > 0.0)
    {
        channel.robustScale = header.global.robustScale;
    }
    return channel;
}

// ---- The documents.

an::StarProfileDocument detectionHeader(const ProfilerSettings& settings, const an::StarFieldSummary& summary,
                                        const ProfileCatalogFigures& figures, const std::uint32_t channelCount)
{
    an::StarProfileDocument header;
    header.parameters.radius = settings.radius;
    header.parameters.sigma = settings.sigma;
    header.parameters.roundness = settings.roundness;
    header.parameters.convergence = settings.convergence;
    header.parameters.relaxChecks = settings.relaxChecks;
    header.parameters.profile =
        settings.moffat ? an::PersistedPsfModel::MoffatFreeBeta : an::PersistedPsfModel::Gaussian;
    header.parameters.minimumBeta = settings.minimumBeta;
    header.parameters.minimumAmplitude = settings.amplitudeRange ? settings.minimumAmplitude : 0.0;
    header.parameters.maximumAmplitude = settings.amplitudeRange ? settings.maximumAmplitude : 0.0;
    header.parameters.maximumRoundness = settings.roundnessRange ? settings.maximumRoundness : 1.0;
    header.global.background = summary.channel.background;
    header.global.backgroundNoise = summary.channel.backgroundNoise;
    header.global.medianAbsoluteDeviation = summary.channel.medianAbsoluteDeviation.value_or(0.0);
    header.global.robustScale = summary.channel.robustScale.value_or(0.0);
    header.global.channelCount = (std::max)(channelCount, 1u);
    // The detector measured one channel; its figures stand in the slot of the channel it measured.
    const std::uint32_t slot = (std::min)(summary.channel.channelIndex, 2u);
    header.global.channelBackgroundNoise[slot] = summary.channel.backgroundNoise;
    header.global.channelMedianAbsoluteDeviation[slot] = summary.channel.medianAbsoluteDeviation.value_or(0.0);
    header.global.channelRobustScale[slot] = summary.channel.robustScale.value_or(0.0);
    return summarizedDocument(std::move(header),
                              ProfileSummary{.field = starFieldFigures(summary), .catalog = figures});
}

an::StarProfileStar profileStar(const an::DetectedStar& star, const StarEnrichment* enrichment)
{
    an::StarProfileStar record;
    record.psf.background = star.psf.background;
    record.psf.amplitude = star.psf.amplitude;
    record.psf.centreX = star.psf.centreX;
    record.psf.centreY = star.psf.centreY;
    record.psf.scaleX = star.psf.scaleX;
    record.psf.scaleY = star.psf.scaleY;
    record.psf.fullWidthX = star.psf.fullWidthX;
    record.psf.fullWidthY = star.psf.fullWidthY;
    record.psf.fullWidthXArcseconds = star.psf.fullWidthXArcseconds.value_or(0.0);
    record.psf.fullWidthYArcseconds = star.psf.fullWidthYArcseconds.value_or(0.0);
    record.psf.angle = star.psf.angleDegrees;
    record.psf.residualRootMeanSquare = star.psf.residualRootMeanSquare;
    record.psf.saturation = star.psf.saturationLevel;
    record.psf.boxRadius = static_cast<std::int32_t>(star.psf.boxRadius);
    record.psf.saturated = star.psf.saturated;
    // The document states minus one for a Gaussian's exponent.
    record.psf.beta = star.psf.beta.value_or(-1.0);
    record.psf.profile = persistedModelOf(star.psf.model);
    record.position.x = star.positionX;
    record.position.y = star.positionY;
    record.photometry.valid = star.instrumentalMagnitude.has_value();
    record.photometry.magnitude = star.instrumentalMagnitude.value_or(0.0);
    record.photometry.signalToNoise = star.signalToNoise.value_or(0.0);
    record.uncertainty.background = star.uncertainty.background.value_or(0.0);
    record.uncertainty.amplitude = star.uncertainty.amplitude.value_or(0.0);
    record.uncertainty.centreX = star.uncertainty.centreX.value_or(0.0);
    record.uncertainty.centreY = star.uncertainty.centreY.value_or(0.0);
    record.uncertainty.scaleX = star.uncertainty.scaleX.value_or(0.0);
    record.uncertainty.scaleY = star.uncertainty.scaleY.value_or(0.0);
    record.uncertainty.angle = star.uncertainty.angle.value_or(0.0);
    record.uncertainty.beta = star.uncertainty.beta.value_or(0.0);
    record.astrometry.channel = static_cast<std::int32_t>(star.channelIndex);
    record.astrometry.units = "px";
    if (enrichment != nullptr && enrichment->direction.has_value())
    {
        record.astrometry.rightAscension = enrichment->direction->rightAscensionDegrees;
        record.astrometry.declination = enrichment->direction->declinationDegrees;
        record.astrometry.hasWorldCoordinates = true;
    }
    if (enrichment != nullptr && enrichment->match.has_value())
    {
        record.astrometry.catalogId = enrichment->match->identifier;
        record.astrometry.catalogMagnitudeG = enrichment->match->magnitudeG;
        record.astrometry.colorIndexBpRp = enrichment->match->colorIndexBpMinusRp.value_or(0.0);
        record.astrometry.matchSeparationArcseconds = enrichment->match->separationArcseconds;
        record.astrometry.hasCatalogMatch = true;
    }
    record.metrics.roundness = star.metrics.roundness;
    record.metrics.circularity = star.metrics.circularity;
    record.metrics.fullWidth = star.metrics.meanFullWidth;
    return record;
}

an::StarProfileDocument profileDocument(an::StarProfileDocument header, const std::span<const an::DetectedStar> stars,
                                        const StarEnrichmentTable& enrichment, const bool manuallyEdited)
{
    header.stars.clear();
    header.stars.reserve(stars.size());
    for (const an::DetectedStar& star : stars)
    {
        header.stars.push_back(profileStar(star, enrichmentOf(enrichment, star)));
    }
    header.manuallyEdited = manuallyEdited;
    header.global.catalogMatchedCount = static_cast<std::uint64_t>(
        std::count_if(header.stars.begin(), header.stars.end(),
                      [](const an::StarProfileStar& record) { return record.astrometry.hasCatalogMatch; }));
    return header;
}

an::StarProfileDocument summarizedDocument(an::StarProfileDocument document, const ProfileSummary& summary)
{
    an::StarProfileGlobal& global = document.global;
    global.fullWidth = summary.field.fullWidth.value_or(0.0);
    global.roundness = summary.field.roundness.value_or(0.0);
    global.quality = summary.field.quality.value_or(0.0);
    global.signalToNoise = summary.field.signalToNoise.value_or(0.0);
    global.catalogMatchedCount = summary.catalog.matchedCount;
    global.zeroPointG = summary.catalog.zeroPointG.value_or(0.0);
    global.zeroPointError = summary.catalog.zeroPointError.value_or(0.0);
    global.limitingMagnitude = summary.catalog.limitingMagnitude.value_or(0.0);
    return document;
}

LoadedProfile loadedProfile(const an::StarProfileDocument& document)
{
    LoadedProfile loaded;
    // The positions are read as the document states them, in engine pixel coordinates.
    loaded.stars = process_utils::starsOfProfile(document);
    loaded.header = document;
    const std::size_t count = (std::min)(document.stars.size(), loaded.stars.size());
    for (std::size_t index = 0u; index < count; ++index)
    {
        const an::StarProfileStar& record = document.stars[index];
        StarEnrichment enrichment;
        if (record.astrometry.hasWorldCoordinates)
        {
            enrichment.direction = an::SkyCoordinate{.rightAscensionDegrees = record.astrometry.rightAscension,
                                                     .declinationDegrees = record.astrometry.declination};
        }
        if (record.astrometry.hasCatalogMatch)
        {
            StarCatalogMatch match;
            match.identifier = record.astrometry.catalogId;
            match.magnitudeG = record.astrometry.catalogMagnitudeG;
            match.colorIndexBpMinusRp = record.astrometry.colorIndexBpRp;
            match.separationArcseconds = record.astrometry.matchSeparationArcseconds;
            enrichment.match = std::move(match);
        }
        if (enrichment.direction.has_value() || enrichment.match.has_value())
        {
            loaded.enrichment.insert_or_assign(starPositionKey(loaded.stars[index]), std::move(enrichment));
        }
    }
    loaded.header.stars.clear();
    return loaded;
}

} // namespace an::ui::processes
