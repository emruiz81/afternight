// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The image menu's mirrors and turns, which the view makes of its own image and the non-interactive processes make of
/// every frame of a sequence: each one exact in every representation, the cards dropped by the one policy every
/// geometry change follows while the solution the cards state turns with the pixels, one history step that undoes, and
/// a sequence another run holds left alone.

#include "Test_ProcessesGeometry/GeometryTestSupport.h"

#include "app/PlateSolveTypes.h"
#include "controls/ImageViewCompanions.h"
#include "processes/ChannelActions.h"

#include <AfterNightEngine/Algorithms/Astrometry/SipDistortion.h>
#include <AfterNightEngine/Algorithms/Astrometry/WcsCards.h>
#include <AfterNightEngine/Algorithms/Astrometry/WcsSolution.h>
#include <AfterNightEngine/Algorithms/Geometry/Geometry.h>
#include <AfterNightEngine/Image/ImageMetadata.h>

#include <QTemporaryDir>

#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace
{

namespace fixtures = an::tests::fixtures;
using namespace an::tests::processes;
using namespace an::tests::processes::channels;
using namespace an::tests::processes::geometry;

/// One turn or mirror as the menu runs it, the history step it records, where each of its samples comes from, the
/// engine's name for it, and where a point of the turned frame sat in a frame of a width and a height.
struct Turn
{
    const char* name;
    std::function<void(const an::ui::ImageOperationsCoordinator&)> run;
    const char* step;
    bool swapsAxes;
    std::function<double(const fixtures::FixtureSamples&, std::uint32_t, std::uint32_t, std::uint32_t)> from;
    an::ImageOrientation orientation;
    std::function<an::PixelCoordinate(an::PixelCoordinate, double, double)> back;
};

[[nodiscard]] const std::vector<Turn>& turns()
{
    static const std::vector<Turn> table{
        {"HorizontalMirror", [](const auto& o) { o.horizontalMirror(); }, "Image Horizontal Mirror", false,
         [](const auto& s, std::uint32_t x, std::uint32_t y, std::uint32_t c) {
             return s.value(s.width() - 1u - x, y, c);
         },
         an::ImageOrientation::MirrorHorizontal,
         [](an::PixelCoordinate at, double w, double) { return an::PixelCoordinate{.x = w - at.x, .y = at.y}; }},
        {"VerticalMirror", [](const auto& o) { o.verticalMirror(); }, "Image Vertical Mirror", false,
         [](const auto& s, std::uint32_t x, std::uint32_t y, std::uint32_t c) {
             return s.value(x, s.height() - 1u - y, c);
         },
         an::ImageOrientation::MirrorVertical,
         [](an::PixelCoordinate at, double, double h) { return an::PixelCoordinate{.x = at.x, .y = h - at.y}; }},
        {"Rotate180", [](const auto& o) { o.rotate180Degree(); }, "Image Rotation", false,
         [](const auto& s, std::uint32_t x, std::uint32_t y, std::uint32_t c) {
             return s.value(s.width() - 1u - x, s.height() - 1u - y, c);
         },
         an::ImageOrientation::Rotate180,
         [](an::PixelCoordinate at, double w, double h) { return an::PixelCoordinate{.x = w - at.x, .y = h - at.y}; }},
        {"Rotate90Right", [](const auto& o) { o.rotate90DegreeRight(); }, "Image Rotation", true,
         [](const auto& s, std::uint32_t x, std::uint32_t y, std::uint32_t c) {
             return s.value(y, s.height() - 1u - x, c);
         },
         an::ImageOrientation::Rotate90Clockwise,
         [](an::PixelCoordinate at, double, double h) { return an::PixelCoordinate{.x = at.y, .y = h - at.x}; }},
        {"Rotate90Left", [](const auto& o) { o.rotate90DegreeLeft(); }, "Image Rotation", true,
         [](const auto& s, std::uint32_t x, std::uint32_t y, std::uint32_t c) {
             return s.value(s.width() - 1u - y, x, c);
         },
         an::ImageOrientation::Rotate270Clockwise,
         [](an::PixelCoordinate at, double w, double) { return an::PixelCoordinate{.x = w - at.y, .y = at.x}; }}};
    return table;
}

/// A solution of a frame whose reference pixel is off its centre, tilted, with a distortion in both directions.
[[nodiscard]] an::WcsSolution distortedSolution(std::uint32_t width, std::uint32_t height)
{
    constexpr double kScale = 2.4 / 3600.0;
    an::SipDistortionRequest bend;
    bend.referencePixel = {.x = 0.4 * width, .y = 0.55 * height};
    bend.forwardX.order = 3u;
    bend.forwardX.coefficients[2][0] = 4.0e-4;
    bend.forwardX.coefficients[1][2] = -3.0e-5;
    bend.forwardY.order = 2u;
    bend.forwardY.coefficients[1][1] = 2.5e-4;
    bend.inverseX.order = 3u;
    bend.inverseX.coefficients[2][0] = -4.0e-4;
    bend.inverseX.coefficients[1][2] = 3.0e-5;
    bend.inverseY.order = 2u;
    bend.inverseY.coefficients[1][1] = -2.5e-4;
    an::WcsSolutionRequest request;
    request.referencePixel = bend.referencePixel;
    request.referencePoint = {.rightAscensionDegrees = 83.82, .declinationDegrees = -5.39};
    request.linear = {.cd11 = -0.96 * kScale, .cd12 = 0.28 * kScale, .cd21 = 0.28 * kScale, .cd22 = 0.96 * kScale};
    request.imageWidth = width;
    request.imageHeight = height;
    request.distortion = an::SipDistortion::create(bend).value();
    return an::WcsSolution::create(request).value();
}

/// The metadata a solved frame carries: its object, its solution as cards and summary, and the card of its solver.
[[nodiscard]] an::ImageMetadata solvedMetadata(const an::WcsSolution& solution)
{
    const an::CodecMetadata plain =
        an::CodecMetadata::create(an::SourceEncoding{},
                                  {an::CodecCard::create(an::CodecNamespace::Fits, "OBJECT", "'M 42'", "").value(),
                                   an::CodecCard::create(an::CodecNamespace::Fits, "PLTSOLVR", "'ASTAP'", "").value()})
            .value();
    return an::ImageMetadata::create(an::AcquisitionMetadata{}, an::ImageSemantics{},
                                     solution.toAstrometricSolution().value(), an::Provenance{},
                                     an::withWcsCards(plain, solution).value(), std::nullopt);
}

/// Holds a turned image's metadata to a solution that places every point where the source's placed what turned there,
/// its distortion kept.
void expectSolutionTurned(const an::ImageMetadata& made, const an::ImageDescriptor& result,
                          const an::WcsSolution& truth, const Turn& turn)
{
    EXPECT_TRUE(made.astrometry().present());
    EXPECT_TRUE(hasCard(made, "PLTSOLVR")) << "the solver's card stays beside its solution";
    EXPECT_TRUE(hasCard(made, "OBJECT"));
    const an::Result<an::WcsSolution> carried =
        an::ui::readImageWcsSolution(made.codec().cards(), result.extent().width(), result.extent().height());
    ASSERT_TRUE(carried.hasValue()) << carried.status().message();
    EXPECT_TRUE(carried->distortion().hasForwardModel() && carried->distortion().hasInverseModel());
    const double width = result.extent().width();
    const double height = result.extent().height();
    for (const an::PixelCoordinate at :
         {an::PixelCoordinate{.x = 0.5, .y = 0.5}, an::PixelCoordinate{.x = width - 0.5, .y = 0.5},
          an::PixelCoordinate{.x = 0.3 * width, .y = height - 1.5}})
    {
        const an::PixelCoordinate before = turn.back(at, truth.imageWidth(), truth.imageHeight());
        const an::Result<an::SkyCoordinate> now = carried->pixelToWorld(at);
        const an::Result<an::SkyCoordinate> then = truth.pixelToWorld(before);
        ASSERT_TRUE(now.hasValue() && then.hasValue());
        EXPECT_NEAR(now->rightAscensionDegrees, then->rightAscensionDegrees, 1.0e-9);
        EXPECT_NEAR(now->declinationDegrees, then->declinationDegrees, 1.0e-9);
    }
}

class ImageTurnsTest : public ::testing::TestWithParam<std::size_t>
{
protected:
    [[nodiscard]] const Turn& turn() const
    {
        return turns()[GetParam()];
    }

    void SetUp() override
    {
        m_context = openProcessContext(4u);
        ASSERT_NE(m_context, nullptr);
        m_installed.emplace(*m_context);
    }

    void TearDown() override
    {
        m_installed.reset();
        m_context.reset();
    }

    [[nodiscard]] ProcessTestContext& context() const
    {
        return *m_context;
    }

    [[nodiscard]] const an::consumer::EngineSession& session() const
    {
        return m_context->engineSession();
    }

private:
    std::unique_ptr<ProcessTestContext> m_context;
    std::optional<InstalledContext> m_installed;
};

std::string turnName(const ::testing::TestParamInfo<std::size_t>& info)
{
    return turns()[info.param].name;
}

} // namespace

// representation: every representation is turned exactly, each sample one of the source's, and kept.
TEST_P(ImageTurnsTest, EveryRepresentationIsTurnedExactlyAndKept)
{
    const fixtures::FixtureImage* image = fixtures::fixtureNamed("scene-rgb-float32");
    const std::optional<fixtures::FixtureSamples> samples = sceneSamples("scene-rgb-float32");
    ASSERT_TRUE(image != nullptr && samples.has_value());
    an::Result<an::consumer::ImageAsset> scene =
        an::tests::fixtures::engine::makeImageAsset(session(), *image, *samples);
    ASSERT_TRUE(scene.hasValue());
    for (const an::SampleType type :
         {an::SampleType::UInt8, an::SampleType::Int8, an::SampleType::UInt16, an::SampleType::Int16,
          an::SampleType::UInt32, an::SampleType::Int32, an::SampleType::Float32, an::SampleType::Float64})
    {
        SCOPED_TRACE(an::sampleTypeName(type));
        std::optional<an::consumer::ImageAsset> converted = convertedTo(session(), *scene, type);
        ASSERT_TRUE(converted.has_value());
        ViewHandle target = assetView(std::move(*converted), "target");
        activate(context(), *target);
        const std::optional<fixtures::FixtureSamples> source = documentSamples(target->document());
        ASSERT_TRUE(source.has_value());
        turn().run(imageOperations());
        ASSERT_TRUE(settleAll(context()));
        const std::optional<fixtures::FixtureSamples> turned = documentSamples(target->document());
        ASSERT_TRUE(turned.has_value());
        EXPECT_EQ(target->imageDescriptor()->sampleType(), type);
        ASSERT_EQ(turned->width(), turn().swapsAxes ? source->height() : source->width());
        ASSERT_EQ(turned->height(), turn().swapsAxes ? source->width() : source->height());
        bool exact = true;
        for (std::uint32_t c = 0u; c < turned->channelCount() && exact; ++c)
        {
            for (std::uint32_t y = 0u; y < turned->height() && exact; ++y)
            {
                for (std::uint32_t x = 0u; x < turned->width() && exact; ++x)
                {
                    exact = turned->value(x, y, c) == turn().from(*source, x, y, c);
                }
            }
        }
        EXPECT_TRUE(exact) << "a sample is not the source's sample it turned to";
        dropView(context(), target);
    }
}

// astrometry: a turn moves whole samples, so the solution the cards state turns with them exactly, its distortion too;
// undoing the turn brings the source's back.
TEST_P(ImageTurnsTest, ATurnCarriesTheSolutionWithItsDistortion)
{
    const std::optional<an::consumer::ImageAsset> plain = sceneAsset(session(), "scene-rgb-float32");
    ASSERT_TRUE(plain.has_value());
    const an::ImageExtent extent = plain->descriptor()->extent();
    const an::WcsSolution truth = distortedSolution(extent.width(), extent.height());
    std::optional<an::consumer::ImageAsset> solved = withMetadata(session(), *plain, solvedMetadata(truth));
    ASSERT_TRUE(solved.has_value());
    ViewHandle target = assetView(std::move(*solved), "target");
    activate(context(), *target);
    ASSERT_TRUE(target->imageSolution().has_value());
    turn().run(imageOperations());
    ASSERT_TRUE(settleAll(context()));
    const std::optional<an::ImageMetadata> made = documentMetadata(target->document());
    ASSERT_TRUE(made.has_value());
    expectSolutionTurned(*made, *target->imageDescriptor(), truth, turn());
    EXPECT_TRUE(target->imageSolution().has_value()) << "the view shows the turned image's solution";
    dropView(context(), target);
}

// astrometry: a sequence's turn takes each frame through the same rule, so a solved frame's solution turns with it.
TEST_P(ImageTurnsTest, AFrameOfATurnedSequenceCarriesItsSolution)
{
    const std::optional<an::consumer::ImageAsset> plain = sceneAsset(session(), "scene-rgb-uint16");
    ASSERT_TRUE(plain.has_value());
    const an::ImageExtent extent = plain->descriptor()->extent();
    const an::WcsSolution truth = distortedSolution(extent.width(), extent.height());
    const std::optional<an::consumer::ImageAsset> solved = withMetadata(session(), *plain, solvedMetadata(truth));
    ASSERT_TRUE(solved.has_value());
    an::Result<an::ui::ExecutionScope> scope = an::ui::ExecutionScope::admit(
        session(), an::ui::ExecutionRequest{.purpose = an::consumer::OperationPurpose::Apply}, {});
    an::Result<an::consumer::AssetReadLease> lease = solved->read();
    ASSERT_TRUE(scope.hasValue() && lease.hasValue());
    an::Result<an::consumer::ImageAsset> turned =
        process_utils::orientedImageOf(*scope, an::ui::ProcessSource::of(*lease), turn().orientation);
    lease->release();
    scope->finish(turned.hasValue() ? an::Status::success() : turned.status());
    ASSERT_TRUE(turned.hasValue()) << turned.status().message();
    an::Result<an::consumer::AssetReadLease> made = turned->read();
    ASSERT_TRUE(made.hasValue());
    const an::ImageMetadata metadata = std::visit([](const auto& typed) { return typed.metadata(); }, made->image());
    expectSolutionTurned(metadata, *turned->descriptor(), truth, turn());
}

// metadata: a turn keeps the acquisition record, the meaning and the frame's observing context, and drops the codec's
// other cards, the one policy every geometry change follows; a solution no card states has nothing to turn, and goes.
TEST_P(ImageTurnsTest, ATurnKeepsTheRecordAndDropsTheCardsAndASolutionNoCardStates)
{
    const fixtures::FixtureImage* image = fixtures::fixtureNamed("scene-rgb-float32");
    const std::optional<fixtures::FixtureSamples> samples = sceneSamples("scene-rgb-float32");
    ASSERT_TRUE(image != nullptr && samples.has_value());
    an::Result<an::consumer::ImageAsset> scene =
        an::tests::fixtures::engine::makeImageAsset(session(), *image, *samples);
    ASSERT_TRUE(scene.hasValue());
    std::optional<an::consumer::ImageAsset> described = withMetadata(session(), *scene, describedMetadata());
    ASSERT_TRUE(described.has_value());
    ViewHandle target = assetView(std::move(*described), "target");
    activate(context(), *target);
    turn().run(imageOperations());
    ASSERT_TRUE(settleAll(context()));
    an::Result<an::consumer::AssetReadLease> lease = target->document().read();
    ASSERT_TRUE(lease.hasValue());
    const an::ImageMetadata& metadata =
        std::visit([](const auto& typed) -> const an::ImageMetadata& { return typed.metadata(); }, lease->image());
    EXPECT_EQ(metadata.acquisition(), describedMetadata().acquisition());
    EXPECT_FALSE(metadata.astrometry().present());
    ASSERT_EQ(metadata.codec().cards().size(), 1u) << "the observing context stays and no other card";
    EXPECT_EQ(metadata.codec().cards().front().keyword(), "OBJECT");
    EXPECT_EQ(metadata.codec().cards().front().value(), "'M 42'");
    EXPECT_EQ(metadata.semantics().transferFunction(), an::TransferFunction::Linear);
    ASSERT_FALSE(metadata.provenance().entries().empty());
    EXPECT_EQ(metadata.provenance().entries().back().operation(), "an::transformImageGeometry");
    lease->release();
    dropView(context(), target);
}

// history: a turn is one history step under the view's name for it, and undoing it brings the image back.
TEST_P(ImageTurnsTest, ATurnIsOneHistoryStepThatUndoes)
{
    ViewHandle target = sceneView(session(), "scene-rgb-uint16");
    ASSERT_NE(target, nullptr);
    activate(context(), *target);
    const std::optional<fixtures::FixtureSamples> source = documentSamples(target->document());
    turn().run(imageOperations());
    ASSERT_TRUE(settleAll(context()));
    an::ui::IViewHistory* history = target->viewHistory();
    ASSERT_NE(history, nullptr);
    ASSERT_TRUE(history->hasUndo());
    EXPECT_EQ(history->previousStepName(), turn().step);
    ASSERT_TRUE(history->undo());
    ASSERT_TRUE(pumpUntil([history]() { return !history->hasUndo(); }));
    ASSERT_TRUE(settleView(*target));
    const std::optional<fixtures::FixtureSamples> undone = documentSamples(target->document());
    ASSERT_TRUE(source.has_value() && undone.has_value());
    EXPECT_EQ(undone->digest(), source->digest());
    dropView(context(), target);
}

// error: a turn of a sequence another run holds says the view is busy and changes nothing.
TEST_P(ImageTurnsTest, ATurnOfASequenceAnotherRunHoldsSaysItIsBusy)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = writeSceneSequence(session(), directory, {"scene-rgb-uint16"});
    ImageViewControl* sequence = openSequenceView(context(), path, an::SequenceFormat::ImageList);
    ASSERT_NE(sequence, nullptr);
    ASSERT_TRUE(sequence->tryRequestLockForProcessing());
    const int before = static_cast<int>(context().messages.size());
    turn().run(imageOperations());
    ASSERT_TRUE(awaitMessage(context(), before));
    EXPECT_TRUE(context().messages.back().startsWith(QStringLiteral("warning:")))
        << context().messages.back().toStdString();
    EXPECT_EQ(sequence->document().sequence()->sourcePath, path);
    sequence->releaseLockForProcessing();
}

INSTANTIATE_TEST_SUITE_P(Turns, ImageTurnsTest, ::testing::Range<std::size_t>(0u, turns().size()), turnName);
