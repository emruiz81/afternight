// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// What each spatial and noise process decides beyond the numbers its records hold: the noise generator's seed, held
/// across previews and drawn again after an Apply, and the moments it draws; every morphology mode, its circular
/// elements and the selection mode the engine's footprint rank makes possible; the patch denoiser's cap and its
/// refusal of a frame too small for its search; the bilateral filter's
/// derived radius, its colour sigma opening at three times the noise measured in the target and what the filter does at
/// its opening values; opening and closing named in the order they run; the banding reduction's highlight box; a colour
/// CLAHE that equalizes the lightness alone, and an equalized result recorded nonlinear where
/// its body wrote it; the amount a modulated process's parameters start at; and the total variation keeping a value a
/// person set when its algorithm changes.

#include "Test_ProcessesSpatial/SpatialProcessesTestSupport.h"

#include "processes/BandingReductionProcess.h"
#include "processes/BilateralFilterProcess.h"
#include "processes/CLAHEProcess.h"
#include "processes/CosmeticCorrectionProcess.h"
#include "processes/LocalContrastEnhancementProcess.h"
#include "processes/MedianFilterProcess.h"
#include "processes/MorphologicalTransformationProcess.h"
#include "processes/NLBayesProcess.h"
#include "processes/NoiseGeneratorProcess.h"
#include "processes/TotalVariationDenoiseProcess.h"
#include "processes/SpatialProcessSupport.h"

#include "controls/ProgressDialogControl.h"

#include <AfterNightEngine/Algorithms/Color/ChannelScope.h>
#include <AfterNightEngine/Algorithms/NoiseReduction/PatchDenoise.h>
#include <AfterNightEngine/Core/ErrorCode.h>
#include <AfterNightEngine/IO/ProcessingStateCards.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QPushButton>
#include <QSpinBox>
#include <QThreadPool>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <limits>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace
{

using namespace an::tests::processes;
using namespace an::tests::processes::spatial;

/// What an Apply of a dialog, set by `configure`, shows over a fresh view of a document; fails the case when the run
/// does not commit.
template <typename ProcessT>
[[nodiscard]] std::optional<fixtures::FixtureSamples> appliedOver(ProcessTestContext& context,
                                                                  an::ui::ImageDocument&& document,
                                                                  const std::function<void(QWidget&)>& configure)
{
    const TargetView target(context, "target", std::move(document));
    SpatialHandle<ProcessT> process = openSpatial<ProcessT>(target.view());
    setChecked(*process, "preview", false);
    configure(*process);
    process->applyProcess();
    EXPECT_TRUE(settleRun(*process, target.view()));
    EXPECT_EQ(process->runTelemetry().runsCommitted, 1u) << context.errorTexts.join(QStringLiteral("; ")).toStdString();
    return documentSamples(target.view().document());
}

/// What an Apply of a dialog shows over a fixture.
template <typename ProcessT>
[[nodiscard]] std::optional<fixtures::FixtureSamples> appliedOver(ProcessTestContext& context, std::string_view fixture,
                                                                  const std::function<void(QWidget&)>& configure)
{
    std::optional<an::ui::ImageDocument> document = fixtureDocument(context.engineSession(), fixture);
    if (!document.has_value())
    {
        return std::nullopt;
    }
    return appliedOver<ProcessT>(context, std::move(*document), configure);
}

/// Whether two images hold the same samples, a NaN equal to a NaN.
[[nodiscard]] bool identicalSamples(const fixtures::FixtureSamples& left, const fixtures::FixtureSamples& right)
{
    if (left.width() != right.width() || left.height() != right.height() || left.channelCount() != right.channelCount())
    {
        return false;
    }
    for (std::uint32_t c = 0u; c < left.channelCount(); ++c)
    {
        for (std::uint32_t y = 0u; y < left.height(); ++y)
        {
            for (std::uint32_t x = 0u; x < left.width(); ++x)
            {
                const double a = left.value(x, y, c);
                const double b = right.value(x, y, c);
                if (!(a == b || (std::isnan(a) && std::isnan(b))))
                {
                    return false;
                }
            }
        }
    }
    return true;
}

/// Clicks a window's push button by its object name.
void click(const QWidget& window, const char* name)
{
    if (auto* button = widgetNamed<QPushButton>(window, name))
    {
        button->click();
    }
}

/// The Apply button of a window's button box.
[[nodiscard]] QPushButton* applyButton(const QWidget& window)
{
    auto* buttons = widgetNamed<QDialogButtonBox>(window, "buttonBox");
    return buttons != nullptr ? buttons->button(QDialogButtonBox::Apply) : nullptr;
}

/// One component of a colour document's samples, as the engine's channel scope extracts it for a process.
[[nodiscard]] std::optional<fixtures::FixtureSamples>
componentOf(const an::consumer::EngineSession& session, const an::ui::ImageDocument& document, an::ChannelScope scope)
{
    std::optional<an::consumer::OperationScope> operation = an::tests::viewer::admitted(session);
    an::Result<an::consumer::AssetReadLease> lease = document.read();
    if (!operation.has_value() || !lease.hasValue())
    {
        ADD_FAILURE() << "the document cannot be read";
        return std::nullopt;
    }
    std::optional<fixtures::FixtureSamples> component;
    std::visit(
        [&](const auto& image) {
            const std::optional<an::ImageDescriptor> described = image.descriptor();
            const auto view = image.view();
            ASSERT_TRUE(described.has_value() && view.has_value());
            const an::Result<an::ChannelScopePlan> plan =
                an::planChannelScope(an::ui::processChannelScopeRequest(scope, *described));
            ASSERT_TRUE(plan.hasValue()) << plan.status().message();
            const an::Result<an::ImageDescriptor> planeDescriptor = an::channelScopePlaneDescriptor(*plan, *described);
            ASSERT_TRUE(planeDescriptor.hasValue()) << planeDescriptor.status().message();
            ASSERT_EQ(planeDescriptor->sampleType(), an::SampleType::Float32);
            an::Result<an::Image<float>> plane =
                an::Image<float>::create(operation->engine(), *planeDescriptor, an::StorageArrangement::Planar,
                                         an::StorageInitialization::Zeroed);
            ASSERT_TRUE(plane.hasValue()) << plane.status().message();
            {
                std::optional<an::ImageWriteAccess<float>> access = plane->write();
                ASSERT_TRUE(access.has_value());
                const an::Result<an::ChannelScopeResult> extracted = an::extractChannelScope(
                    operation->execution(), *plan,
                    an::ChannelScopeSource{
                        .descriptor = &*described, .samples = view->data(), .layout = &view->layout()},
                    access->view().data(), access->view().layout());
                ASSERT_TRUE(extracted.hasValue()) << extracted.status().message();
            }
            std::string error;
            component = fixtures::engine::readImageSamples(an::consumer::AnyImage(std::move(*plane)), error);
            EXPECT_TRUE(component.has_value()) << error;
        },
        lease->image());
    return component;
}

/// The widths of the runs of cells the circular elements switch on, row by row, for each of the sides the dialog
/// offers; every run is centred.
const std::vector<std::vector<std::size_t>>& circleRuns()
{
    static const std::vector<std::vector<std::size_t>> circles{
        {3, 3, 3},
        {3, 5, 5, 5, 3},
        {3, 5, 7, 7, 7, 5, 3},
        {5, 7, 9, 9, 9, 9, 9, 7, 5},
        {5, 7, 9, 11, 11, 11, 11, 11, 9, 7, 5},
        {5, 9, 11, 11, 13, 13, 13, 13, 13, 11, 11, 9, 5},
        {5, 9, 11, 13, 13, 15, 15, 15, 15, 15, 13, 13, 11, 9, 5},
        {5, 9, 13, 13, 15, 15, 17, 17, 17, 17, 17, 15, 15, 13, 13, 9, 5},
        {7, 11, 13, 15, 17, 17, 19, 19, 19, 19, 19, 19, 19, 17, 17, 15, 13, 11, 7},
        {7, 11, 13, 15, 17, 19, 19, 21, 21, 21, 21, 21, 21, 21, 19, 19, 17, 15, 13, 11, 7},
        {7, 11, 15, 17, 19, 19, 21, 21, 23, 23, 23, 23, 23, 23, 23, 21, 21, 19, 19, 17, 15, 11, 7},
        {7, 11, 15, 17, 19, 21, 21, 23, 23, 25, 25, 25, 25, 25, 25, 25, 23, 23, 21, 21, 19, 17, 15, 11, 7},
    };
    return circles;
}

/// Sets the morphology dialog to an operator, an element side and the circular element of that side.
[[nodiscard]] std::function<void(QWidget&)> morphology(const QString& operatorText, int side, int iterations = 1,
                                                       double selection = 0.5)
{
    return [operatorText, side, iterations, selection](QWidget& window) {
        choose(window, "operatorSelector", operatorText);
        choose(window, "seSizeSelector", QStringLiteral("%1 (%2 elements)").arg(side).arg(side * side));
        click(window, "seCircularButton");
        setWhole(window, "iterationsValue", iterations);
        setReal(window, "selectionValue", selection);
    };
}

/// The side of the noisy star field.
constexpr std::uint32_t kFieldSide = 96u;

/// The level of the noisy star field's sky.
constexpr double kFieldSky = 0.2;

/// A flat sky with white noise of a deviation, and at its centre a star whose core stands 0.6 above it, a Gaussian of a
/// deviation of one and a half pixels; row by row.
[[nodiscard]] std::vector<float> noisyStarField(double deviation)
{
    std::mt19937 random(20261222u);
    std::normal_distribution<double> noise(0.0, deviation);
    std::vector<float> samples(static_cast<std::size_t>(kFieldSide) * kFieldSide);
    const double centre = static_cast<double>(kFieldSide / 2u);
    for (std::uint32_t y = 0u; y < kFieldSide; ++y)
    {
        for (std::uint32_t x = 0u; x < kFieldSide; ++x)
        {
            const double dx = static_cast<double>(x) - centre;
            const double dy = static_cast<double>(y) - centre;
            const double star = 0.6 * std::exp(-(dx * dx + dy * dy) / (2.0 * 1.5 * 1.5));
            samples[static_cast<std::size_t>(y) * kFieldSide + x] =
                static_cast<float>(kFieldSky + noise(random) + star);
        }
    }
    return samples;
}

/// The noisy star field as a grey Float32 document.
[[nodiscard]] std::optional<an::ui::ImageDocument> fieldDocument(const an::consumer::EngineSession& session,
                                                                 const std::vector<float>& field)
{
    return greyDocument(session, kFieldSide, kFieldSide, [&field](std::uint32_t x, std::uint32_t y) {
        return field[static_cast<std::size_t>(y) * kFieldSide + x];
    });
}

/// The background noise the engine measures in a document, in its own units.
[[nodiscard]] std::optional<double> measuredNoise(const an::consumer::EngineSession& session,
                                                  const an::ui::ImageDocument& document)
{
    an::Result<an::consumer::AssetReadLease> lease = document.read();
    std::optional<an::consumer::OperationScope> operation = an::tests::viewer::admitted(session);
    if (!lease.hasValue() || !operation.has_value())
    {
        ADD_FAILURE() << "the document cannot be read";
        return std::nullopt;
    }
    std::optional<double> noise;
    std::visit(
        [&](const auto& image) {
            const std::optional<an::ImageDescriptor> described = image.descriptor();
            const auto view = image.view();
            ASSERT_TRUE(described.has_value() && view.has_value());
            const an::Result<double> measured =
                an::estimateImageNoise(operation->execution(), described->sampleType(), view->data(), view->layout());
            ASSERT_TRUE(measured.hasValue()) << measured.status().message();
            noise = *measured;
        },
        lease->image());
    return noise;
}

/// Turns the event loop until what a window measures as it opens has landed: no worker runs, and what the workers
/// queued to the GUI thread has been delivered.
[[nodiscard]] bool settleOpening()
{
    if (!pumpUntilSettled([]() { return QThreadPool::globalInstance()->activeThreadCount() == 0; }))
    {
        return false;
    }
    pumpQuietly();
    return QThreadPool::globalInstance()->activeThreadCount() == 0;
}

/// The population deviation of a square of a grey image's samples, given by their reader.
[[nodiscard]] double squareDeviation(const std::function<double(std::uint32_t, std::uint32_t)>& sample,
                                     std::uint32_t first, std::uint32_t end)
{
    double sum = 0.0;
    double squares = 0.0;
    double count = 0.0;
    for (std::uint32_t y = first; y < end; ++y)
    {
        for (std::uint32_t x = first; x < end; ++x)
        {
            const double value = sample(x, y);
            sum += value;
            squares += value * value;
            count += 1.0;
        }
    }
    const double mean = sum / count;
    return std::sqrt((std::max)(0.0, squares / count - mean * mean));
}

} // namespace

// The seed is drawn when the dialog opens and held by every preview and run until an Apply completes, which draws the
// next: a preview shows the noise the Apply adds, and two Applies add two different draws.
// A process whose amount the framework blends its result toward the source by starts its parameters at the amount its
// dialog opens at - the whole result - so a run made from default parameters is not blended away.
TEST(ModulationTest, AModulatedProcesssParametersStartAtTheAmountItsDialogOpensAt)
{
    EXPECT_DOUBLE_EQ(BilateralFilterParams{}.amount, 1.0);
    EXPECT_DOUBLE_EQ(CLAHEParams{}.amount, 1.0);
    EXPECT_DOUBLE_EQ(CosmeticCorrectionParams{}.amount, 1.0);
    EXPECT_DOUBLE_EQ(LocalContrastEnhancementParams{}.amount, 1.0);
    EXPECT_DOUBLE_EQ(MorphologicalTransformationParams{}.amount, 1.0);
    EXPECT_DOUBLE_EQ(NLBayesParams{}.amount, 1.0);
}

namespace
{

// A Bayer mosaic of red sites at 0.2, green at 0.5 and blue at 0.1, each with noise of a hundredth either way, and one
// red site planted at 0.5: what a hot pixel of a one-shot-colour camera looks like.
[[nodiscard]] std::optional<an::ui::ImageDocument> plantedMosaic(const an::consumer::EngineSession& session)
{
    fixtures::FixtureImage image;
    image.name = "planted-mosaic";
    image.width = 40u;
    image.height = 32u;
    image.channels = fixtures::FixtureChannels::Mono;
    image.sampleType = fixtures::FixtureSampleType::Float32;
    image.domain = fixtures::FixtureDomain::NormalizedLinear;
    image.cfa = fixtures::FixtureCfa::Rggb;
    fixtures::FixtureSamples samples(image.width, image.height, 1u, image.sampleType);
    std::mt19937 draw(23u);
    std::uniform_real_distribution<double> noise(-0.01, 0.01);
    for (std::uint32_t y = 0u; y < image.height; ++y)
    {
        for (std::uint32_t x = 0u; x < image.width; ++x)
        {
            const double level = (x % 2u == 0u && y % 2u == 0u) ? 0.2 : (x % 2u == 1u && y % 2u == 1u) ? 0.1 : 0.5;
            samples.setValue(x, y, 0u, level + noise(draw));
        }
    }
    samples.setValue(20u, 20u, 0u, 0.5);
    an::Result<an::consumer::ImageAsset> asset = fixtures::engine::makeImageAsset(session, image, samples);
    EXPECT_TRUE(asset.hasValue()) << asset.status().message();
    if (!asset.hasValue())
    {
        return std::nullopt;
    }
    an::Result<an::ui::ImageDocument> document = an::ui::ImageDocument::create(
        std::move(*asset), an::ui::DocumentNames{.displayName = QStringLiteral("planted-mosaic")});
    EXPECT_TRUE(document.hasValue()) << document.status().message();
    return document.hasValue() ? std::optional<an::ui::ImageDocument>(std::move(*document)) : std::nullopt;
}

} // namespace

// Sigma, the method the dialog opens at, measures a mosaic's red site against the red sites around it and repairs it
// from them, and changes nothing else. Fraction compares it with a window of every filter, whose median lies between
// the filters' levels: it repairs the hot site with a colour it never recorded, and takes green sites standing above
// their mixed windows for defects too.
TEST(CosmeticCorrectionTest, AMosaicsHotSiteIsRepairedFromItsOwnFilterUnderSigma)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> planted = plantedMosaic(context->engineSession());
    ASSERT_TRUE(planted.has_value());
    const std::optional<fixtures::FixtureSamples> source = documentSamples(*planted);
    ASSERT_TRUE(source.has_value());
    const auto changedSamples = [&source](const fixtures::FixtureSamples& result) {
        std::size_t changed = 0u;
        for (std::uint32_t y = 0u; y < result.height(); ++y)
        {
            for (std::uint32_t x = 0u; x < result.width(); ++x)
            {
                changed += result.value(x, y, 0u) != source->value(x, y, 0u) ? 1u : 0u;
            }
        }
        return changed;
    };

    const std::optional<fixtures::FixtureSamples> sigma =
        appliedOver<CosmeticCorrectionProcess>(*context, std::move(*planted), [](QWidget& window) {
            auto* method = widgetNamed<QComboBox>(window, "method");
            ASSERT_NE(method, nullptr);
            EXPECT_EQ(method->currentText(), QStringLiteral("Sigma")) << "the method the dialog opens at";
        });
    ASSERT_TRUE(sigma.has_value());
    EXPECT_NEAR(sigma->value(20u, 20u, 0u), 0.2, 0.012) << "repaired from the red sites around it";
    EXPECT_EQ(changedSamples(*sigma), 1u) << "the planted site is the one sample changed";

    std::optional<an::ui::ImageDocument> again = plantedMosaic(context->engineSession());
    ASSERT_TRUE(again.has_value());
    const std::optional<fixtures::FixtureSamples> fraction =
        appliedOver<CosmeticCorrectionProcess>(*context, std::move(*again), [](QWidget& window) {
            choose(window, "method", QStringLiteral("Fraction"));
            setReal(window, "hotPixelsThresholdValue", 0.3);
            if (auto* cold = widgetNamed<QGroupBox>(window, "coldPixelsGroupBox"))
            {
                cold->setChecked(false);
            }
        });
    ASSERT_TRUE(fraction.has_value());
    EXPECT_GT(fraction->value(20u, 20u, 0u), 0.25) << "repaired from a window of every filter";
    EXPECT_GT(changedSamples(*fraction), 10u) << "green sites above their mixed windows taken for defects";
}

TEST(NoiseGeneratorTest, ASeedIsHeldUntilAnApplyCompletesAndDrawnAgainAfter)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document = fixtureDocument(context->engineSession(), "stars-mono-float32");
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "stars", std::move(*document));
    const ProbedWindow window = openProbed<NoiseGeneratorProcess>(target.view());
    setChecked(*window, "preview", false);
    choose(*window, "noiseTypeSelector", QStringLiteral("Gaussian"));
    const an::ui::ProcessRun apply{.kind = an::ui::ProcessRunKind::Apply};

    const an::Result<an::consumer::ImageAsset> first =
        runProbeBody(*window.probe, context->engineSession(), target.view().document(), apply);
    const an::Result<an::consumer::ImageAsset> second =
        runProbeBody(*window.probe, context->engineSession(), target.view().document(), apply);
    ASSERT_TRUE(first.hasValue() && second.hasValue());
    std::string error;
    const std::optional<fixtures::FixtureSamples> firstSamples = fixtures::engine::readAssetSamples(*first, error);
    const std::optional<fixtures::FixtureSamples> secondSamples = fixtures::engine::readAssetSamples(*second, error);
    ASSERT_TRUE(firstSamples.has_value() && secondSamples.has_value()) << error;
    EXPECT_TRUE(identicalSamples(*firstSamples, *secondSamples)) << "the same seed draws the same noise";

    window->applyProcess();
    ASSERT_TRUE(settleRun(*window, target.view()));
    ASSERT_EQ(window->runTelemetry().runsCommitted, 1u) << context->errorTexts.join(QStringLiteral("; ")).toStdString();
    const std::optional<fixtures::FixtureSamples> applied = documentSamples(target.view().document());
    ASSERT_TRUE(applied.has_value());
    EXPECT_TRUE(identicalSamples(*applied, *firstSamples)) << "the Apply added the noise the runs before it drew";

    std::optional<an::ui::ImageDocument> again = fixtureDocument(context->engineSession(), "stars-mono-float32");
    ASSERT_TRUE(again.has_value());
    const an::Result<an::consumer::ImageAsset> next =
        runProbeBody(*window.probe, context->engineSession(), *again, apply);
    ASSERT_TRUE(next.hasValue());
    const std::optional<fixtures::FixtureSamples> nextSamples = fixtures::engine::readAssetSamples(*next, error);
    ASSERT_TRUE(nextSamples.has_value()) << error;
    EXPECT_FALSE(identicalSamples(*nextSamples, *firstSamples)) << "the Apply drew the next seed";
}

// The Gaussian kind adds noise of the mean and variance the dialog states, in fractions of full scale.
TEST(NoiseGeneratorTest, GaussianNoiseHasTheMomentsTheDialogStates)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> flat =
        greyDocument(context->engineSession(), 128u, 96u, [](std::uint32_t, std::uint32_t) { return 0.5f; });
    ASSERT_TRUE(flat.has_value());
    const std::optional<fixtures::FixtureSamples> noisy =
        appliedOver<NoiseGeneratorProcess>(*context, std::move(*flat), [](QWidget& window) {
            choose(window, "noiseTypeSelector", QStringLiteral("Gaussian"));
            setReal(window, "meanValue", 0.0);
            setReal(window, "varValue", 0.01);
        });
    ASSERT_TRUE(noisy.has_value());
    double sum = 0.0;
    double squares = 0.0;
    const double count = 128.0 * 96.0;
    for (std::uint32_t y = 0u; y < 96u; ++y)
    {
        for (std::uint32_t x = 0u; x < 128u; ++x)
        {
            sum += noisy->value(x, y, 0u);
            squares += noisy->value(x, y, 0u) * noisy->value(x, y, 0u);
        }
    }
    const double mean = sum / count;
    const double variance = squares / count - mean * mean;
    EXPECT_NEAR(mean, 0.5, 0.003);
    EXPECT_NEAR(variance, 0.01, 0.0006);
}

// Each kind the list offers draws from a distribution of its own: over a flat grey frame, with one seed and the
// Gaussian's and the speckle's mean 0 and variance 0.01, no two kinds add the same noise.
TEST(NoiseGeneratorTest, EachKindTheListOffersDrawsFromItsOwnDistribution)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> flat =
        greyDocument(context->engineSession(), 64u, 48u, [](std::uint32_t, std::uint32_t) { return 0.5f; });
    ASSERT_TRUE(flat.has_value());
    const TargetView target(*context, "flat", std::move(*flat));
    const ProbedWindow window = openProbed<NoiseGeneratorProcess>(target.view());
    setChecked(*window, "preview", false);
    setReal(*window, "meanValue", 0.0);
    setReal(*window, "varValue", 0.01);
    auto* kinds = widgetNamed<QComboBox>(*window, "noiseTypeSelector");
    ASSERT_NE(kinds, nullptr);
    QStringList offered;
    for (int index = 0; index < kinds->count(); ++index)
    {
        offered << kinds->itemText(index);
    }
    EXPECT_EQ(offered,
              (QStringList{QStringLiteral("Gaussian"), QStringLiteral("Poisson"), QStringLiteral("Salt"),
                           QStringLiteral("Pepper"), QStringLiteral("Salt & Pepper"), QStringLiteral("Speckle")}));
    const an::ui::ProcessRun apply{.kind = an::ui::ProcessRunKind::Apply};
    std::vector<std::pair<QString, fixtures::FixtureSamples>> drawn;
    for (int index = 0; index < kinds->count(); ++index)
    {
        kinds->setCurrentIndex(index);
        const an::Result<an::consumer::ImageAsset> run =
            runProbeBody(*window.probe, context->engineSession(), target.view().document(), apply);
        ASSERT_TRUE(run.hasValue()) << kinds->itemText(index).toStdString() << ": " << run.status().message();
        std::string error;
        std::optional<fixtures::FixtureSamples> samples = fixtures::engine::readAssetSamples(*run, error);
        ASSERT_TRUE(samples.has_value()) << error;
        drawn.emplace_back(kinds->itemText(index), std::move(*samples));
    }
    for (std::size_t first = 0u; first < drawn.size(); ++first)
    {
        for (std::size_t second = first + 1u; second < drawn.size(); ++second)
        {
            EXPECT_FALSE(identicalSamples(drawn[first].second, drawn[second].second))
                << drawn[first].first.toStdString() << " and " << drawn[second].first.toStdString();
        }
    }
}

// The steps of the spatial processes say what ran: total variation its isotropy, with nothing trailing; the noise
// generator the values its kind reads and its seed; morphology its element's size and shape.
TEST(StepTextTest, TheSpatialStepsNameWhatRan)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document = fixtureDocument(context->engineSession(), "stars-mono-float32");
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "stars", std::move(*document));
    {
        SpatialHandle<TotalVariationDenoiseProcess> process = openSpatial<TotalVariationDenoiseProcess>(target.view());
        const std::string step = process->stepOfCurrentSettings().description;
        EXPECT_NE(step.find("Isotropic: true"), std::string::npos) << step;
        EXPECT_EQ(step.find(" - "), std::string::npos) << step;
    }
    {
        SpatialHandle<NoiseGeneratorProcess> process = openSpatial<NoiseGeneratorProcess>(target.view());
        setChecked(*process, "preview", false);
        choose(*process, "noiseTypeSelector", QStringLiteral("Gaussian"));
        setReal(*process, "meanValue", 0.125);
        setReal(*process, "varValue", 0.0035);
        const std::string step = process->stepOfCurrentSettings().description;
        EXPECT_NE(step.find("Mean: 0.125"), std::string::npos) << step;
        EXPECT_NE(step.find("Var: 0.0035"), std::string::npos) << step;
        EXPECT_NE(step.find(" (seed "), std::string::npos) << step;
        EXPECT_EQ(step.find(" - "), std::string::npos) << step;
    }
    {
        SpatialHandle<MorphologicalTransformationProcess> process =
            openSpatial<MorphologicalTransformationProcess>(target.view());
        setChecked(*process, "preview", false);
        morphology(QStringLiteral("Erosion (Minimum)"), 5)(*process);
        const std::string step = process->stepOfCurrentSettings().description;
        EXPECT_NE(step.find("Element: 5 x 5, circular"), std::string::npos) << step;
    }
}

// The circular element of every side the dialog offers switches on the stated runs, cell for cell.
TEST(MorphologyTest, TheCircularElementsSwitchOnTheStatedRuns)
{
    for (const std::vector<std::size_t>& rows : circleRuns())
    {
        const std::size_t side = rows.size();
        SCOPED_TRACE(side);
        const an::ui::StructuringElementGrid element = MorphologicalTransformationProcess::circleElement(side);
        ASSERT_EQ(element.size(), side);
        for (std::size_t row = 0u; row < side; ++row)
        {
            for (std::size_t column = 0u; column < side; ++column)
            {
                const std::size_t distance = column > side / 2u ? column - side / 2u : side / 2u - column;
                EXPECT_EQ(element.at(row, column), distance <= rows[row] / 2u) << row << "," << column;
            }
        }
    }
}

// The selection mode ranks the element's cells: its lowest rank is the erosion by the element, its highest the
// dilation, and its median over a whole three-by-three square is the median filter's.
TEST(MorphologyTest, TheSelectionModeIsTheRankTheErosionAndDilationAreTheExtremesOf)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    const QString selection = QStringLiteral("Morphological Selection");
    const auto eroded = appliedOver<MorphologicalTransformationProcess>(
        *context, "stars-mono-float32", morphology(QStringLiteral("Erosion (Minimum)"), 5));
    const auto lowest = appliedOver<MorphologicalTransformationProcess>(*context, "stars-mono-float32",
                                                                        morphology(selection, 5, 1, 0.0));
    const auto dilated = appliedOver<MorphologicalTransformationProcess>(
        *context, "stars-mono-float32", morphology(QStringLiteral("Dilation (Maximum)"), 5));
    const auto highest = appliedOver<MorphologicalTransformationProcess>(*context, "stars-mono-float32",
                                                                         morphology(selection, 5, 1, 1.0));
    ASSERT_TRUE(eroded.has_value() && lowest.has_value() && dilated.has_value() && highest.has_value());
    EXPECT_TRUE(identicalSamples(*eroded, *lowest));
    EXPECT_TRUE(identicalSamples(*dilated, *highest));

    const auto median =
        appliedOver<MorphologicalTransformationProcess>(*context, "stars-mono-float32", [&](QWidget& window) {
            choose(window, "operatorSelector", selection);
            choose(window, "seSizeSelector", QStringLiteral("3 (9 elements)"));
            click(window, "seFillButton");
            setReal(window, "selectionValue", 0.5);
        });
    const auto filtered = appliedOver<MedianFilterProcess>(
        *context, "stars-mono-float32", [](QWidget& window) { choose(window, "kernelSize", QStringLiteral("3x3")); });
    ASSERT_TRUE(median.has_value() && filtered.has_value());
    EXPECT_TRUE(identicalSamples(*median, *filtered));
}

// Iterations are as many as the dialog asks for, past the sixteen one engine call repeats: twenty erosions by a whole
// three-by-three square are the minimum over the forty-one-wide square inside the image.
TEST(MorphologyTest, IterationsPastOneCallsRepeatsAreAllApplied)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document =
        fixtureDocument(context->engineSession(), "stars-mono-float32-wide");
    ASSERT_TRUE(document.has_value());
    const std::optional<fixtures::FixtureSamples> source = documentSamples(*document);
    ASSERT_TRUE(source.has_value());
    const auto eroded =
        appliedOver<MorphologicalTransformationProcess>(*context, std::move(*document), [](QWidget& window) {
            choose(window, "operatorSelector", QStringLiteral("Erosion (Minimum)"));
            choose(window, "seSizeSelector", QStringLiteral("3 (9 elements)"));
            click(window, "seFillButton");
            setWhole(window, "iterationsValue", 20);
        });
    ASSERT_TRUE(eroded.has_value());
    const auto width = static_cast<std::int64_t>(source->width());
    const auto height = static_cast<std::int64_t>(source->height());
    for (std::int64_t y = 0; y < height; ++y)
    {
        for (std::int64_t x = 0; x < width; ++x)
        {
            double lowest = std::numeric_limits<double>::infinity();
            for (std::int64_t v = (std::max)(std::int64_t{0}, y - 20); v <= (std::min)(height - 1, y + 20); ++v)
            {
                for (std::int64_t u = (std::max)(std::int64_t{0}, x - 20); u <= (std::min)(width - 1, x + 20); ++u)
                {
                    lowest = (std::min)(lowest, source->value(static_cast<std::uint32_t>(u),
                                                              static_cast<std::uint32_t>(v), 0u));
                }
            }
            ASSERT_EQ(eroded->value(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y), 0u), lowest)
                << x << "," << y;
        }
    }
}

// Opening is an erosion and then a dilation, and its label says so; closing is a dilation and then an erosion. Each is
// the two applied one after the other, sample for sample.
TEST(MorphologyTest, OpeningAndClosingNameTheOrderTheyRunIn)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    const std::vector<std::tuple<QString, QString, QString>> composites{
        {QStringLiteral("Opening (Erosion, then Dilation)"), QStringLiteral("Erosion (Minimum)"),
         QStringLiteral("Dilation (Maximum)")},
        {QStringLiteral("Closing (Dilation, then Erosion)"), QStringLiteral("Dilation (Maximum)"),
         QStringLiteral("Erosion (Minimum)")},
    };
    for (const auto& [composite, first, second] : composites)
    {
        SCOPED_TRACE(composite.toStdString());
        const auto whole =
            appliedOver<MorphologicalTransformationProcess>(*context, "stars-mono-float32", morphology(composite, 5));
        const auto once =
            appliedOver<MorphologicalTransformationProcess>(*context, "stars-mono-float32", morphology(first, 5));
        ASSERT_TRUE(whole.has_value() && once.has_value());
        std::optional<an::ui::ImageDocument> between = greyDocument(
            context->engineSession(), once->width(), once->height(),
            [&once](std::uint32_t x, std::uint32_t y) { return static_cast<float>(once->value(x, y, 0u)); });
        ASSERT_TRUE(between.has_value());
        const auto twice =
            appliedOver<MorphologicalTransformationProcess>(*context, std::move(*between), morphology(second, 5));
        ASSERT_TRUE(twice.has_value());
        EXPECT_TRUE(identicalSamples(*whole, *twice));
    }
}

// An element with no cell switched on has nothing to apply: Apply is unavailable until a cell is.
TEST(MorphologyTest, AnEmptyElementCannotBeApplied)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document = fixtureDocument(context->engineSession(), "stars-mono-float32");
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "stars", std::move(*document));
    SpatialHandle<MorphologicalTransformationProcess> process =
        openSpatial<MorphologicalTransformationProcess>(target.view());
    QPushButton* apply = applyButton(*process);
    ASSERT_NE(apply, nullptr);
    EXPECT_TRUE(apply->isEnabled());
    click(*process, "seClearButton");
    EXPECT_FALSE(apply->isEnabled());
    click(*process, "seCrossButton");
    EXPECT_TRUE(apply->isEnabled());
}

// The dialog offers no more second-step iterations than the engine runs.
namespace
{

/// Presses a window's Reset.
void pressReset(const QWidget& window)
{
    auto* box = window.findChild<QDialogButtonBox*>();
    ASSERT_NE(box, nullptr);
    ASSERT_NE(box->button(QDialogButtonBox::Reset), nullptr);
    box->button(QDialogButtonBox::Reset)->click();
}

} // namespace

// The total variation keeps the epsilon and the iterations a person set when its algorithm changes; values still at the
// algorithm's own defaults follow the algorithm chosen.
TEST(TotalVariationTest, AnAlgorithmChangeKeepsTheValuesAPersonSet)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document = fixtureDocument(context->engineSession(), "stars-mono-float32");
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "stars", std::move(*document));
    SpatialHandle<TotalVariationDenoiseProcess> process = openSpatial<TotalVariationDenoiseProcess>(target.view());
    auto* epsilon = widgetNamed<QDoubleSpinBox>(*process, "epsValue");
    auto* iterations = widgetNamed<QSpinBox>(*process, "maxIterationsValue");
    ASSERT_TRUE(epsilon != nullptr && iterations != nullptr);

    choose(*process, "algorithmSelector", QStringLiteral("Chambolle"));
    EXPECT_DOUBLE_EQ(epsilon->value(), 0.0002) << "a value at Bregman's default follows the algorithm";
    EXPECT_EQ(iterations->value(), 200);
    choose(*process, "algorithmSelector", QStringLiteral("Bregman"));
    EXPECT_DOUBLE_EQ(epsilon->value(), 0.001);
    EXPECT_EQ(iterations->value(), 100);

    setReal(*process, "epsValue", 0.005);
    choose(*process, "algorithmSelector", QStringLiteral("Chambolle"));
    EXPECT_DOUBLE_EQ(epsilon->value(), 0.005) << "a person's epsilon is kept";
    EXPECT_EQ(iterations->value(), 200) << "the iterations were still Bregman's default";
    setWhole(*process, "maxIterationsValue", 300);
    choose(*process, "algorithmSelector", QStringLiteral("Bregman"));
    EXPECT_DOUBLE_EQ(epsilon->value(), 0.005);
    EXPECT_EQ(iterations->value(), 300) << "a person's iterations are kept";

    pressReset(*process);
    EXPECT_EQ(widgetNamed<QComboBox>(*process, "algorithmSelector")->currentText(), QStringLiteral("Bregman"));
    EXPECT_DOUBLE_EQ(epsilon->value(), 0.001);
    EXPECT_EQ(iterations->value(), 100);
}

TEST(NLBayesTest, TheSecondStepIterationsStopWhereTheEnginesDo)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document = fixtureDocument(context->engineSession(), "stars-mono-float32");
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "stars", std::move(*document));
    SpatialHandle<NLBayesProcess> process = openSpatial<NLBayesProcess>(target.view());
    auto* iterations = widgetNamed<QSpinBox>(*process, "sosIterations");
    ASSERT_NE(iterations, nullptr);
    EXPECT_EQ(iterations->maximum(), static_cast<int>(an::kMaximumPatchDenoiseIterations));
}

// A frame narrower than one search window at the stated noise is refused under the framework's error, and the image is
// left as it was.
TEST(NLBayesTest, AFrameNarrowerThanItsSearchWindowIsRefusedAndKept)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document =
        greyDocument(context->engineSession(), 12u, 10u, [](std::uint32_t x, std::uint32_t y) {
            return 0.02f * static_cast<float>((x * 5u + y * 3u) % 40u);
        });
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "small", std::move(*document));
    const std::optional<fixtures::FixtureSamples> before = documentSamples(target.view().document());
    ASSERT_TRUE(before.has_value());
    SpatialHandle<NLBayesProcess> process = openSpatial<NLBayesProcess>(target.view());
    setChecked(*process, "preview", false);
    setChecked(*process, "autoSigma", false);
    setReal(*process, "sigmaValue", 12.0);
    process->applyProcess();
    ASSERT_TRUE(settleRun(*process, target.view()));
    EXPECT_EQ(process->runTelemetry().runsFailed, 1u);
    ASSERT_FALSE(context->errorTexts.isEmpty());
    EXPECT_TRUE(context->errorTexts.back().contains(QStringLiteral("search window")))
        << context->errorTexts.back().toStdString();
    const std::optional<fixtures::FixtureSamples> after = documentSamples(target.view().document());
    ASSERT_TRUE(after.has_value());
    EXPECT_TRUE(identicalSamples(*before, *after));
}

// A diameter of zero derives the neighbourhood from the spatial sigma, held to the widest the engine filters - the
// dialog's own defaults among them, which would otherwise ask for a radius of forty-five.
TEST(BilateralFilterTest, ADerivedRadiusIsHeldToTheWidestTheEngineFilters)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document =
        fixtureDocument(context->engineSession(), "stars-mono-float32-wide");
    ASSERT_TRUE(document.has_value());
    const std::optional<fixtures::FixtureSamples> source = documentSamples(*document);
    ASSERT_TRUE(source.has_value());
    const std::optional<fixtures::FixtureSamples> filtered =
        appliedOver<BilateralFilterProcess>(*context, std::move(*document), [](QWidget& window) {
            setReal(window, "diameterValue", 0.0);
            setReal(window, "sigmaSpaceValue", 30.0);
            setReal(window, "sigmaColorValue", 0.1);
        });
    ASSERT_TRUE(filtered.has_value());
    EXPECT_FALSE(identicalSamples(*source, *filtered));
}

// Sigma Color opens at three times the noise the engine measures in the target, a fraction of full scale from 0 to 1
// with four decimals, with From the image ticked. A typed value is the person's and unticks it; ticking it again
// brings the measured value back.
TEST(BilateralFilterTest, TheColourSigmaOpensAtThreeTimesTheNoiseMeasuredInTheTarget)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    const std::vector<float> field = noisyStarField(0.004);
    std::optional<an::ui::ImageDocument> document = fieldDocument(context->engineSession(), field);
    ASSERT_TRUE(document.has_value());
    const std::optional<double> noise = measuredNoise(context->engineSession(), *document);
    ASSERT_TRUE(noise.has_value());
    ASSERT_GT(*noise, 0.002);
    ASSERT_LT(*noise, 0.006);
    const double expected = 3.0 * *noise;

    const TargetView target(*context, "field", std::move(*document));
    SpatialHandle<BilateralFilterProcess> process = openSpatial<BilateralFilterProcess>(target.view());
    setChecked(*process, "preview", false);
    ASSERT_TRUE(settleOpening());
    auto* sigma = widgetNamed<QDoubleSpinBox>(*process, "sigmaColorValue");
    ASSERT_NE(sigma, nullptr);
    EXPECT_EQ(sigma->minimum(), 0.0);
    EXPECT_EQ(sigma->maximum(), 1.0);
    EXPECT_EQ(sigma->decimals(), 4);
    EXPECT_NEAR(sigma->value(), expected, 0.5e-4 + 1e-12);
    auto* fromImage = widgetNamed<QCheckBox>(*process, "sigmaColorFromImage");
    ASSERT_NE(fromImage, nullptr);
    EXPECT_TRUE(fromImage->isChecked());

    sigma->setValue(0.05);
    EXPECT_FALSE(fromImage->isChecked()) << "a typed value is the person's";
    EXPECT_DOUBLE_EQ(sigma->value(), 0.05);
    fromImage->setChecked(true);
    EXPECT_NEAR(sigma->value(), expected, 0.5e-4 + 1e-12);
}

// At its opening values the filter smooths the grain of a flat patch and keeps the core of a star. A plain mean over
// the disc, which a colour sigma far above the image's differences makes of it, flattens the star to two thirds of its
// height.
TEST(BilateralFilterTest, AtItsOpeningValuesTheFilterSmoothsTheGrainAndKeepsAStarsCore)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    const std::vector<float> field = noisyStarField(0.004);
    std::optional<an::ui::ImageDocument> document = fieldDocument(context->engineSession(), field);
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "field", std::move(*document));
    SpatialHandle<BilateralFilterProcess> process = openSpatial<BilateralFilterProcess>(target.view());
    setChecked(*process, "preview", false);
    ASSERT_TRUE(settleOpening());
    process->applyProcess();
    ASSERT_TRUE(settleRun(*process, target.view()));
    ASSERT_EQ(process->runTelemetry().runsCommitted, 1u)
        << context->errorTexts.join(QStringLiteral("; ")).toStdString();
    const std::optional<fixtures::FixtureSamples> filtered = documentSamples(target.view().document());
    ASSERT_TRUE(filtered.has_value());

    const double before = squareDeviation(
        [&field](std::uint32_t x, std::uint32_t y) {
            return static_cast<double>(field[static_cast<std::size_t>(y) * kFieldSide + x]);
        },
        4u, 36u);
    const double after =
        squareDeviation([&filtered](std::uint32_t x, std::uint32_t y) { return filtered->value(x, y, 0u); }, 4u, 36u);
    EXPECT_LT(after, 0.6 * before) << "the grain of the flat patch";
    const std::uint32_t centre = kFieldSide / 2u;
    const double core = static_cast<double>(field[static_cast<std::size_t>(centre) * kFieldSide + centre]) - kFieldSky;
    EXPECT_GT(filtered->value(centre, centre, 0u) - kFieldSky, 0.9 * core) << "the star's core";
}

// The highlight box says what it does: the samples above its point are left out of the measurement of each row, and
// still corrected with the rest. The step names the point as the dialog does, Sigma.
TEST(BandingReductionTest, TheHighlightBoxSaysItLeavesThemOutOfTheMeasurementAndTheStepSaysSigma)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    std::optional<an::ui::ImageDocument> document = fixtureDocument(context->engineSession(), "stars-mono-float32");
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "stars", std::move(*document));
    const ProbedWindow window = openProbed<BandingReductionProcess>(target.view());
    auto* box = widgetNamed<QCheckBox>(*window, "protectFromHighlights");
    ASSERT_NE(box, nullptr);
    EXPECT_EQ(box->text(), QStringLiteral("Exclude highlights from the measurement"));
    box->setChecked(true);
    setReal(*window, "sigmaValue", 2.0);
    const std::string step = window.probe->step().description;
    EXPECT_NE(step.find(", Sigma 2,"), std::string::npos) << step;
    EXPECT_EQ(step.find("Inv Sigma"), std::string::npos) << step;
}

// The ranking filters read a floating plane's non-finite samples as meaning nothing, and an integer plane under its own
// rule: every integer sample is a finite number, so the finite-only rule would read the same samples, and the all-valid
// rule leaves the engine its faster paths - the median's sorting network, which the finite-only rule turns away.
TEST(RankingFilterTest, AnIntegerPlaneIsReadUnderItsOwnRuleAndAFloatingOneUnderTheFiniteOnlyRule)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    an::Result<an::consumer::SessionHold> hold = context->engineSession().hold();
    ASSERT_TRUE(hold.hasValue());
    for (const an::SampleType type :
         {an::SampleType::UInt8, an::SampleType::Int8, an::SampleType::UInt16, an::SampleType::Int16,
          an::SampleType::UInt32, an::SampleType::Int32, an::SampleType::Float32, an::SampleType::Float64})
    {
        const std::optional<an::ImageDescriptor> described =
            an::tests::viewer::describeImage(hold->engine(), type, 8u, 6u, Channels::Grey);
        ASSERT_TRUE(described.has_value());
        const an::ChannelScopeInput input{.descriptor = &*described};
        ASSERT_TRUE(input.validity.descriptor.isAllValid());
        const process_utils::PlaneSelection ranked(input, process_utils::NonFiniteSamples::MeanNothing);
        const bool floating = type == an::SampleType::Float32 || type == an::SampleType::Float64;
        EXPECT_EQ(ranked.selection().validity.rule(),
                  floating ? an::ValidityRule::FiniteOnly : an::ValidityRule::AllValid)
            << an::sampleTypeName(type);
        const process_utils::PlaneSelection stated(input);
        EXPECT_EQ(stated.selection().validity.rule(), an::ValidityRule::AllValid) << an::sampleTypeName(type);
    }
}

// A colour image is equalized in its CIE lightness alone: its a* and b* are what they were, its lightness is not, and
// an alpha channel is carried untouched.
TEST(CLAHETest, AColourImageIsEqualizedInItsLightnessAlone)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    const auto value = [](std::uint32_t x, std::uint32_t y, std::uint32_t c) {
        const float ramp = 0.1f + 0.6f * static_cast<float>((x * 3u + y * 5u + c * 7u) % 32u) / 31.0f;
        return c == 3u ? 0.25f + 0.01f * static_cast<float>(x % 7u) : ramp * (c == 0u ? 1.0f : (c == 1u ? 0.8f : 0.6f));
    };
    std::optional<an::ui::ImageDocument> document =
        an::tests::viewer::makeDocument<float>(context->engineSession(), 64u, 48u, Channels::Rgba, value);
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "colour", std::move(*document));
    const auto sourceA = componentOf(context->engineSession(), target.view().document(), an::ChannelScope::CieA);
    const auto sourceB = componentOf(context->engineSession(), target.view().document(), an::ChannelScope::CieB);
    const auto sourceL =
        componentOf(context->engineSession(), target.view().document(), an::ChannelScope::CieLightness);
    ASSERT_TRUE(sourceA.has_value() && sourceB.has_value() && sourceL.has_value());

    SpatialHandle<CLAHEProcess> process = openSpatial<CLAHEProcess>(target.view());
    setChecked(*process, "preview", false);
    setReal(*process, "contrastLimitValue", 4.0);
    process->applyProcess();
    ASSERT_TRUE(settleRun(*process, target.view()));
    ASSERT_EQ(process->runTelemetry().runsCommitted, 1u)
        << context->errorTexts.join(QStringLiteral("; ")).toStdString();

    const auto resultA = componentOf(context->engineSession(), target.view().document(), an::ChannelScope::CieA);
    const auto resultB = componentOf(context->engineSession(), target.view().document(), an::ChannelScope::CieB);
    const auto resultL =
        componentOf(context->engineSession(), target.view().document(), an::ChannelScope::CieLightness);
    ASSERT_TRUE(resultA.has_value() && resultB.has_value() && resultL.has_value());
    double lightnessMoved = 0.0;
    for (std::uint32_t y = 0u; y < 48u; ++y)
    {
        for (std::uint32_t x = 0u; x < 64u; ++x)
        {
            ASSERT_NEAR(resultA->value(x, y, 0u), sourceA->value(x, y, 0u), 1e-3) << x << "," << y;
            ASSERT_NEAR(resultB->value(x, y, 0u), sourceB->value(x, y, 0u), 1e-3) << x << "," << y;
            ASSERT_EQ(documentSample(target.view().document(), x, y, 3u), static_cast<double>(value(x, y, 3u)))
                << x << "," << y;
            lightnessMoved = (std::max)(lightnessMoved, std::abs(resultL->value(x, y, 0u) - sourceL->value(x, y, 0u)));
        }
    }
    EXPECT_GT(lightnessMoved, 1e-2);
}

// An equalized result is recorded nonlinear where the body wrote it: the run's destination keeps its image and its
// samples - nothing of them is copied to restate the cards - and its cards and its lineage name the equalization.
TEST(CLAHETest, AnApplysResultIsRecordedNonlinearWhereTheBodyWroteIt)
{
    std::unique_ptr<ProcessTestContext> context = openProcessContext();
    ASSERT_NE(context, nullptr);
    const InstalledContext installed(*context);
    const SpatialProcessSpec* clahe = spatialProcess("actionCLA_Histogram_Equalization");
    ASSERT_NE(clahe, nullptr);
    std::optional<an::ui::ImageDocument> document =
        greyDocument(context->engineSession(), 64u, 48u, [](std::uint32_t x, std::uint32_t y) {
            return 0.1f + 0.6f * static_cast<float>((x * 3u + y * 5u) % 32u) / 31.0f;
        });
    ASSERT_TRUE(document.has_value());
    const TargetView target(*context, "grey", std::move(*document));
    const ProbedWindow window = clahe->open(target.view());
    clahe->configure(*window);

    an::Result<an::consumer::AssetReadLease> lease = target.view().document().read();
    ASSERT_TRUE(lease.hasValue());
    const an::ui::ProcessSource source = an::ui::ProcessSource::of(*lease);
    an::Result<an::ui::ExecutionScope> scope = an::ui::ExecutionScope::admit(
        context->engineSession(), an::ui::ExecutionRequest{.purpose = an::consumer::OperationPurpose::Apply},
        an::ui::ExecutionObserver{});
    ASSERT_TRUE(scope.hasValue()) << scope.status().message();
    an::Result<an::ui::ProcessDestination> destination =
        an::ui::ProcessDestination::copyOf(context->engineSession(), scope->engine(), scope->execution(), source);
    ASSERT_TRUE(destination.hasValue()) << destination.status().message();
    const auto samplesOf = [](const an::consumer::AssetWriteLease& result) {
        return std::visit([](const auto& typed) -> const void* { return typed.view()->data(); }, result.image());
    };
    const std::uint64_t identity = destination->asset().assetIdentity();
    const void* const samples = samplesOf(destination->asset());

    const an::Status ran =
        window.probe->runBody(source, *destination, an::ui::ProcessRun{.kind = an::ui::ProcessRunKind::Apply}, *scope);
    scope->finish(ran);
    ASSERT_TRUE(ran.ok()) << ran.message();
    EXPECT_EQ(destination->asset().assetIdentity(), identity) << "the result was replaced by a copy of it";
    EXPECT_EQ(samplesOf(destination->asset()), samples) << "the result's samples were copied";
    const an::ImageMetadata metadata =
        std::visit([](const auto& typed) { return typed.metadata(); }, destination->asset().image());
    const an::ProcessingStateRecord state = an::readProcessingStateCards(metadata.codec());
    EXPECT_EQ(state.linearity, an::RecordedLinearity::Nonlinear);
    EXPECT_EQ(state.operation, "clahe");
    ASSERT_FALSE(metadata.provenance().entries().empty());
    EXPECT_EQ(metadata.provenance().entries().back().operation(), "clahe");
}
