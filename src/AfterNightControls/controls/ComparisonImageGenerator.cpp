// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The comparison's difference image over the engine's image difference, multiplied by its gain with the engine's
/// pointwise scale, and its measurement over the engine's basic statistics.

#include "controls/ComparisonImageGenerator.h"

#include <AfterNightConsumerRuntime/OperationScope.h>

#include <AfterNightEngine/Algorithms/Pointwise/Arithmetic.h>
#include <AfterNightEngine/Algorithms/Pointwise/ImageDifference.h>
#include <AfterNightEngine/Algorithms/Pointwise/PointwiseExecution.h>
#include <AfterNightEngine/Algorithms/Statistics/BasicStatistics.h>
#include <AfterNightEngine/Core/ErrorCode.h>
#include <AfterNightEngine/Image/Image.h>
#include <AfterNightEngine/Image/ImageSemantics.h>
#include <AfterNightEngine/Image/OperationEffect.h>
#include <AfterNightEngine/Image/OperationTransition.h>
#include <AfterNightEngine/Image/ValidityDescriptor.h>
#include <AfterNightEngine/Image/ValidityMask.h>
#include <AfterNightEngine/Runtime/EngineContext.h>
#include <AfterNightEngine/Runtime/ExecutionContext.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <utility>

namespace an::ui
{

namespace
{

/// What the comparison's difference is: the engine's image difference, with every sample it did not write left not a
/// number, so the result states its validity itself rather than carrying a mask.
inline constexpr an::OperationEffect kComparisonDifferenceEffect{
    .samples = an::SampleEffect::Writes,
    .description = an::DescriptionEffect::Restates,
    .semantics = an::SemanticEffect::Restates,
    .solution = an::SolutionEffect::Preserves,
    .codecMetadata = an::CodecMetadataEffect::Drops,
    .outputIntent = an::OutputIntentEffect::Withdraws,
    .validity = {.policy = an::ValidityPolicy::Regenerate,
                 .produced = *an::ValidityDescriptor::create({.rule = an::ValidityRule::FiniteOnly})}};

/// A failure the comparison decided, which no engine call produced.
[[nodiscard]] an::Status refusal(an::ErrorCode code, std::string message)
{
    return an::Status::failure(code, std::move(message));
}

/// One image the difference reads: its description, samples and validity.
struct DifferenceInput
{
    std::optional<an::ImageDescriptor> descriptor;
    an::ImageDifferenceSource source{};
    std::optional<an::ImageLayout> layout;
    std::optional<an::ValidityMaskView<const std::uint8_t>> mask;
};

/// Describes an image under a lease as a difference input. The input borrows the lease's samples, so the lease
/// outlives it.
[[nodiscard]] an::Status describeInput(const an::consumer::AssetReadLease& lease, DifferenceInput& input)
{
    an::Status described = an::Status::success();
    lease.visit([&](const auto& typed) {
        const auto view = typed.view();
        input.descriptor = typed.descriptor();
        if (!view.has_value() || !input.descriptor.has_value())
        {
            described = refusal(an::ErrorCode::NotInitialized, "an image of the comparison holds nothing");
            return;
        }
        input.layout = view->layout();
        input.source.samples = view->data();
        input.source.validity.descriptor = typed.metadata().semantics().validity();
    });
    if (described.failed())
    {
        return described;
    }
    if (const an::ValidityMask* mask = lease.validity(); mask != nullptr)
    {
        input.mask = mask->view();
        input.source.validity.mask = input.mask.has_value() ? &*input.mask : nullptr;
    }
    input.source.descriptor = &*input.descriptor;
    input.source.layout = &*input.layout;
    return an::Status::success();
}

/// Multiplies every difference a planar Float32 image holds by a gain, in the image's own domain; a sample that is not
/// a number takes no part and stays as it is.
[[nodiscard]] an::Status scaleDifference(const an::ExecutionContext& execution, const an::ImageView<float>& view,
                                         an::NumericDomain domain, double gain)
{
    an::PointwisePlanShape shape;
    shape.sampleType = an::SampleType::Float32;
    shape.numericDomain = domain;
    shape.channelCount = view.layout().extent().channelCount();
    const an::Result<an::PointwiseProgram> program = an::buildScaleBiasProgram(shape, gain, 0.0);
    if (!program.hasValue())
    {
        return program.status();
    }
    const std::array<an::PointwiseImageView, 1u> sources{
        an::PointwiseImageView{.samples = view.data(), .layout = &view.layout()}};
    const an::Result<an::PointwiseExecutionResult> ran = an::executePointwiseProgram(
        execution, *program, sources, an::PointwiseMutableImageView{.samples = view.data(), .layout = &view.layout()},
        an::KernelValidityView{.descriptor = kComparisonDifferenceEffect.validity.produced});
    return ran.hasValue() ? an::Status::success() : ran.status();
}

} // namespace

bool DifferenceMeasurement::identical() const noexcept
{
    bool compared = false;
    for (const ChannelDifference& channel : channels)
    {
        if (channel.largest != 0.0)
        {
            return false;
        }
        compared = compared || channel.samples > 0u;
    }
    return compared;
}

an::Result<an::consumer::ImageAsset> buildDifferenceImage(const an::consumer::EngineSession& session,
                                                          const an::consumer::ImageAsset& left,
                                                          const an::consumer::ImageAsset& right,
                                                          const ComparisonDifferenceOptions& options,
                                                          std::stop_token stop)
{
    if (!std::isfinite(options.gain) || options.gain <= 0.0)
    {
        return refusal(an::ErrorCode::InvalidArgument, "the difference's gain is not a number above zero");
    }
    an::Result<an::consumer::AssetReadLease> leftLease = left.read(stop);
    if (!leftLease.hasValue())
    {
        return leftLease.status();
    }
    an::Result<an::consumer::AssetReadLease> rightLease = right.read(stop);
    if (!rightLease.hasValue())
    {
        return rightLease.status();
    }
    DifferenceInput leftInput;
    DifferenceInput rightInput;
    if (an::Status described = describeInput(*leftLease, leftInput); described.failed())
    {
        return described;
    }
    if (an::Status described = describeInput(*rightLease, rightInput); described.failed())
    {
        return described;
    }

    an::Result<an::consumer::OperationScope> scope = session.admit(
        an::consumer::OperationRequest{.purpose = an::consumer::OperationPurpose::Preview, .stopToken = stop});
    if (!scope.hasValue())
    {
        return scope.status();
    }
    const an::Result<an::ImageDifferencePlan> plan = an::planImageDifference(an::ImageDifferenceRequest{
        .measure = options.grayscale ? an::ImageDifferenceMeasure::MeanAbsolute : an::ImageDifferenceMeasure::Absolute,
        .output = an::SampleType::Float32});
    if (!plan.hasValue())
    {
        return plan.status();
    }
    const an::Result<an::ImageDescriptor> described =
        an::imageDifferenceDescriptor(*plan, *leftInput.descriptor, *rightInput.descriptor);
    if (!described.hasValue())
    {
        return described.status();
    }

    return leftLease->visit([&](const auto& leftImage) -> an::Result<an::consumer::ImageAsset> {
        an::Result<an::Image<float>> difference =
            an::Image<float>::createDestination(scope->engine(), *described, an::StorageArrangement::Planar,
                                                an::StorageInitialization::Uninitialized, leftImage);
        if (!difference.hasValue())
        {
            return difference.status();
        }
        {
            const std::optional<an::ImageWriteAccess<float>> access = difference->write();
            if (!access.has_value())
            {
                return refusal(an::ErrorCode::NotInitialized, "the difference holds nothing");
            }
            // A sample the difference does not write is invalid, and says so by not being a number.
            float* samples = access->view().data();
            std::fill_n(samples, access->view().layout().totalBytes() / sizeof(float),
                        std::numeric_limits<float>::quiet_NaN());
            const an::Result<an::ImageDifferenceResult> computed = an::computeImageDifference(
                scope->execution(), *plan, leftInput.source, rightInput.source, samples, access->view().layout());
            if (!computed.hasValue())
            {
                return computed.status();
            }
            if (options.gain != 1.0)
            {
                if (an::Status scaled =
                        scaleDifference(scope->execution(), access->view(), described->numericDomain(), options.gain);
                    scaled.failed())
                {
                    return scaled;
                }
            }
        }
        an::ImageSemanticsRequest meaning = leftImage.metadata().semantics().toRequest();
        meaning.validity = kComparisonDifferenceEffect.validity.produced;
        const an::Result<an::ImageSemantics> semantics = an::ImageSemantics::create(meaning);
        if (!semantics.hasValue())
        {
            return semantics.status();
        }
        const an::Result<an::MetadataTransition> change = an::operationTransition(
            kComparisonDifferenceEffect,
            an::OperationOutcome{.operation = "an::computeImageDifference",
                                 .detail = options.grayscale ? "the comparison's mean absolute difference"
                                                             : "the comparison's absolute difference",
                                 .semantics = *semantics});
        if (!change.hasValue())
        {
            return change.status();
        }
        if (an::Status recorded = difference->transition(*change); recorded.failed())
        {
            return recorded;
        }
        scope->end();
        return an::consumer::ImageAsset::adopt(session, an::consumer::AnyImage(std::move(*difference)));
    });
}

an::Result<DifferenceMeasurement> measureImageDifference(const an::consumer::EngineSession& session,
                                                         const an::consumer::ImageAsset& left,
                                                         const an::consumer::ImageAsset& right, std::stop_token stop)
{
    an::Result<an::consumer::ImageAsset> difference = buildDifferenceImage(session, left, right, {}, stop);
    if (!difference.hasValue())
    {
        return difference.status();
    }
    an::Result<an::consumer::AssetReadLease> lease = difference->read(stop);
    if (!lease.hasValue())
    {
        return lease.status();
    }
    an::Result<an::consumer::OperationScope> scope = session.admit(
        an::consumer::OperationRequest{.purpose = an::consumer::OperationPurpose::Preview, .stopToken = stop});
    if (!scope.hasValue())
    {
        return scope.status();
    }

    // The difference holds a number where both images did, and not a number elsewhere: each channel is read over the
    // finite samples alone.
    const an::StatisticsSelection finite{.validity = kComparisonDifferenceEffect.validity.produced};
    DifferenceMeasurement measured;
    an::Status outcome = an::Status::success();
    lease->visit([&](const auto& typed) {
        const auto view = typed.view();
        const std::optional<an::ImageDescriptor> described = typed.descriptor();
        if (!view.has_value() || !described.has_value())
        {
            outcome = refusal(an::ErrorCode::NotInitialized, "the difference holds nothing");
            return;
        }
        measured.domain = described->numericDomain();
        const std::uint32_t channels = described->extent().channelCount();
        measured.channels.reserve(channels);
        for (std::uint32_t channel = 0u; channel < channels; ++channel)
        {
            const an::Result<an::BasicStatistics> statistics =
                an::computeBasicStatistics(scope->execution(), *view, channel, finite);
            if (!statistics.hasValue())
            {
                // A channel where neither image holds a number measures nothing.
                if (statistics.status().code() == an::ErrorCode::EmptySelection)
                {
                    measured.channels.push_back(ChannelDifference{});
                    continue;
                }
                outcome = statistics.status();
                return;
            }
            measured.channels.push_back(ChannelDifference{
                .meanAbsolute = statistics->mean,
                .rootMeanSquare = std::sqrt(statistics->mean * statistics->mean + statistics->populationVariance),
                .largest = statistics->maximum,
                .samples = statistics->selection.valid});
        }
    });
    if (outcome.failed())
    {
        return outcome;
    }
    scope->end();
    return measured;
}

} // namespace an::ui
