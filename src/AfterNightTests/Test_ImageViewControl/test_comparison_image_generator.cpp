// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The comparison view's difference image over the engine's image difference: per channel or as the grey mean, Float32
/// in the images' common domain, refused across shapes, zero for two equal signed images and multiplied by a gain; and
/// the measurement of a difference, channel by channel, over the samples both images hold a number for.

#include "Test_ControlsViewer/ViewerTestContext.h"

#include "controls/ComparisonImageGenerator.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace
{

using namespace an::tests::viewer;

class ComparisonImageGenerator : public ::testing::Test
{
protected:
    void SetUp() override
    {
        std::optional<TestSessionProvider> provider = openProvider(2u);
        ASSERT_TRUE(provider.has_value());
        m_provider.emplace(std::move(*provider));
    }

    [[nodiscard]] const an::consumer::EngineSession& session() const
    {
        return m_provider->engineSession();
    }

    std::optional<TestSessionProvider> m_provider;
};

TEST_F(ComparisonImageGenerator, BuildsDeterministicMonoDifferenceImage)
{
    std::optional<an::consumer::ImageAsset> left =
        makeAsset<float>(session(), 2u, 1u, Channels::Grey,
                         [](std::uint32_t x, std::uint32_t, std::uint32_t) { return x == 0u ? 0.2f : 0.8f; });
    std::optional<an::consumer::ImageAsset> right =
        makeAsset<float>(session(), 2u, 1u, Channels::Grey,
                         [](std::uint32_t x, std::uint32_t, std::uint32_t) { return x == 0u ? 0.5f : 0.1f; });
    ASSERT_TRUE(left.has_value() && right.has_value());

    an::Result<an::consumer::ImageAsset> difference = an::ui::buildDifferenceImage(session(), *left, *right, {}, {});
    ASSERT_TRUE(difference.hasValue()) << difference.status().message();
    ASSERT_TRUE(difference->descriptor().has_value());
    EXPECT_EQ(difference->descriptor()->extent().width(), 2u);
    EXPECT_EQ(difference->descriptor()->extent().height(), 1u);
    EXPECT_EQ(difference->descriptor()->extent().channelCount(), 1u);
    EXPECT_EQ(difference->descriptor()->sampleType(), an::SampleType::Float32);
    EXPECT_NEAR(*sampleOf<float>(*difference, 0u, 0u), 0.3f, 1.0e-6f);
    EXPECT_NEAR(*sampleOf<float>(*difference, 1u, 0u), 0.7f, 1.0e-6f);
}

TEST_F(ComparisonImageGenerator, SupportsGrayscaleDifferenceReduction)
{
    std::optional<an::consumer::ImageAsset> left =
        makeAsset<float>(session(), 1u, 1u, Channels::Rgb, [](std::uint32_t, std::uint32_t, std::uint32_t c) {
            return c == 0u ? 0.1f : (c == 1u ? 0.4f : 0.9f);
        });
    std::optional<an::consumer::ImageAsset> right =
        makeAsset<float>(session(), 1u, 1u, Channels::Rgb, [](std::uint32_t, std::uint32_t, std::uint32_t c) {
            return c == 0u ? 0.6f : (c == 1u ? 0.2f : 0.3f);
        });
    ASSERT_TRUE(left.has_value() && right.has_value());

    an::Result<an::consumer::ImageAsset> difference = an::ui::buildDifferenceImage(
        session(), *left, *right, an::ui::ComparisonDifferenceOptions{.grayscale = true}, {});
    ASSERT_TRUE(difference.hasValue()) << difference.status().message();
    EXPECT_EQ(difference->descriptor()->extent().channelCount(), 1u);
    EXPECT_NEAR(*sampleOf<float>(*difference, 0u, 0u), (0.5f + 0.2f + 0.6f) / 3.0f, 1.0e-6f);
}

TEST_F(ComparisonImageGenerator, RejectsIncompatibleImageGeometry)
{
    const auto zero = [](std::uint32_t, std::uint32_t, std::uint32_t) { return 0.0f; };
    std::optional<an::consumer::ImageAsset> left = makeAsset<float>(session(), 2u, 1u, Channels::Grey, zero);
    std::optional<an::consumer::ImageAsset> right = makeAsset<float>(session(), 3u, 1u, Channels::Grey, zero);
    ASSERT_TRUE(left.has_value() && right.has_value());

    const an::Result<an::consumer::ImageAsset> difference =
        an::ui::buildDifferenceImage(session(), *left, *right, {}, {});
    EXPECT_FALSE(difference.hasValue());
}

// Two equal signed images differ by zero everywhere, not by the lowest code an offset reading would give.
TEST_F(ComparisonImageGenerator, TwoEqualSignedImagesDifferByNothing)
{
    const auto signedRamp = [](std::uint32_t x, std::uint32_t y, std::uint32_t) {
        return static_cast<std::int16_t>(-20000 + 1000 * static_cast<int>(x) - 500 * static_cast<int>(y));
    };
    std::optional<an::consumer::ImageAsset> left =
        makeAsset<std::int16_t>(session(), 6u, 4u, Channels::Grey, signedRamp);
    std::optional<an::consumer::ImageAsset> right =
        makeAsset<std::int16_t>(session(), 6u, 4u, Channels::Grey, signedRamp);
    ASSERT_TRUE(left.has_value() && right.has_value());

    an::Result<an::consumer::ImageAsset> difference = an::ui::buildDifferenceImage(session(), *left, *right, {}, {});
    ASSERT_TRUE(difference.hasValue()) << difference.status().message();
    for (std::uint32_t y = 0u; y < 4u; ++y)
    {
        for (std::uint32_t x = 0u; x < 6u; ++x)
        {
            const std::optional<float> sample = sampleOf<float>(*difference, x, y);
            ASSERT_TRUE(sample.has_value());
            EXPECT_EQ(*sample, 0.0f) << x << "," << y;
        }
    }
}

// The gain multiplies every difference the image holds, and a gain that is not a positive number is refused.
TEST_F(ComparisonImageGenerator, MultipliesTheDifferenceByItsGain)
{
    std::optional<an::consumer::ImageAsset> left =
        makeAsset<float>(session(), 2u, 1u, Channels::Grey,
                         [](std::uint32_t x, std::uint32_t, std::uint32_t) { return x == 0u ? 0.2f : 0.8f; });
    std::optional<an::consumer::ImageAsset> right =
        makeAsset<float>(session(), 2u, 1u, Channels::Grey,
                         [](std::uint32_t x, std::uint32_t, std::uint32_t) { return x == 0u ? 0.25f : 0.6f; });
    ASSERT_TRUE(left.has_value() && right.has_value());

    an::Result<an::consumer::ImageAsset> difference =
        an::ui::buildDifferenceImage(session(), *left, *right, an::ui::ComparisonDifferenceOptions{.gain = 4.0}, {});
    ASSERT_TRUE(difference.hasValue()) << difference.status().message();
    EXPECT_NEAR(*sampleOf<float>(*difference, 0u, 0u), 0.2f, 1.0e-6f);
    EXPECT_NEAR(*sampleOf<float>(*difference, 1u, 0u), 0.8f, 1.0e-6f);

    for (const double refused : {0.0, -2.0, std::numeric_limits<double>::infinity()})
    {
        const an::Result<an::consumer::ImageAsset> scaled = an::ui::buildDifferenceImage(
            session(), *left, *right, an::ui::ComparisonDifferenceOptions{.gain = refused}, {});
        ASSERT_FALSE(scaled.hasValue()) << refused;
        EXPECT_EQ(scaled.status().code(), an::ErrorCode::InvalidArgument) << refused;
    }
}

// Each channel's figures are those of its own absolute differences: their mean, the root of the mean of their squares
// and the largest, in the images' domain.
TEST_F(ComparisonImageGenerator, MeasuresEachChannelsMeanRootMeanSquareAndLargestDifference)
{
    // Red differs by 0.1 and 0.3, green by 0.2 everywhere, blue by nothing.
    std::optional<an::consumer::ImageAsset> left =
        makeAsset<float>(session(), 2u, 1u, Channels::Rgb, [](std::uint32_t x, std::uint32_t, std::uint32_t c) {
            return c == 0u ? (x == 0u ? 0.5f : 0.4f) : (c == 1u ? 0.3f : 0.7f);
        });
    std::optional<an::consumer::ImageAsset> right =
        makeAsset<float>(session(), 2u, 1u, Channels::Rgb, [](std::uint32_t x, std::uint32_t, std::uint32_t c) {
            return c == 0u ? (x == 0u ? 0.4f : 0.7f) : (c == 1u ? 0.5f : 0.7f);
        });
    ASSERT_TRUE(left.has_value() && right.has_value());

    const an::Result<an::ui::DifferenceMeasurement> measured =
        an::ui::measureImageDifference(session(), *left, *right, {});
    ASSERT_TRUE(measured.hasValue()) << measured.status().message();
    ASSERT_EQ(measured->channels.size(), 3u);
    EXPECT_EQ(measured->domain, an::NumericDomain::NormalizedLinear);
    EXPECT_FALSE(measured->identical());

    const an::ui::ChannelDifference& red = measured->channels[0];
    EXPECT_EQ(red.samples, 2u);
    EXPECT_NEAR(red.meanAbsolute, 0.2, 1.0e-6);
    EXPECT_NEAR(red.rootMeanSquare, std::sqrt((0.01 + 0.09) / 2.0), 1.0e-6);
    EXPECT_NEAR(red.largest, 0.3, 1.0e-6);

    const an::ui::ChannelDifference& green = measured->channels[1];
    EXPECT_NEAR(green.meanAbsolute, 0.2, 1.0e-6);
    EXPECT_NEAR(green.rootMeanSquare, 0.2, 1.0e-6);
    EXPECT_NEAR(green.largest, 0.2, 1.0e-6);

    const an::ui::ChannelDifference& blue = measured->channels[2];
    EXPECT_EQ(blue.meanAbsolute, 0.0);
    EXPECT_EQ(blue.rootMeanSquare, 0.0);
    EXPECT_EQ(blue.largest, 0.0);
}

// An image measured against a copy of itself differs by nothing in any channel.
TEST_F(ComparisonImageGenerator, MeasuresNothingBetweenAnImageAndACopyOfIt)
{
    const auto ramp = [](std::uint32_t x, std::uint32_t y, std::uint32_t c) {
        return 0.05f * static_cast<float>(x) + 0.1f * static_cast<float>(y) + 0.01f * static_cast<float>(c);
    };
    std::optional<an::consumer::ImageAsset> left = makeAsset<float>(session(), 5u, 4u, Channels::Rgb, ramp);
    std::optional<an::consumer::ImageAsset> right = makeAsset<float>(session(), 5u, 4u, Channels::Rgb, ramp);
    ASSERT_TRUE(left.has_value() && right.has_value());

    const an::Result<an::ui::DifferenceMeasurement> measured =
        an::ui::measureImageDifference(session(), *left, *right, {});
    ASSERT_TRUE(measured.hasValue()) << measured.status().message();
    ASSERT_EQ(measured->channels.size(), 3u);
    EXPECT_TRUE(measured->identical());
    for (const an::ui::ChannelDifference& channel : measured->channels)
    {
        EXPECT_EQ(channel.samples, 20u);
        EXPECT_EQ(channel.meanAbsolute, 0.0);
        EXPECT_EQ(channel.rootMeanSquare, 0.0);
        EXPECT_EQ(channel.largest, 0.0);
    }
}

// A sample one image holds no number for takes no part, and two images of other channels are refused.
TEST_F(ComparisonImageGenerator, MeasuresOnlyTheSamplesBothImagesHoldANumberFor)
{
    std::optional<an::consumer::ImageAsset> left =
        makeAsset<float>(session(), 3u, 1u, Channels::Grey, [](std::uint32_t x, std::uint32_t, std::uint32_t) {
            return x == 1u ? std::numeric_limits<float>::quiet_NaN() : 0.5f;
        });
    std::optional<an::consumer::ImageAsset> right =
        makeAsset<float>(session(), 3u, 1u, Channels::Grey,
                         [](std::uint32_t x, std::uint32_t, std::uint32_t) { return x == 0u ? 0.25f : 0.5f; });
    std::optional<an::consumer::ImageAsset> colour = makeAsset<float>(
        session(), 3u, 1u, Channels::Rgb, [](std::uint32_t, std::uint32_t, std::uint32_t) { return 0.5f; });
    ASSERT_TRUE(left.has_value() && right.has_value() && colour.has_value());

    const an::Result<an::ui::DifferenceMeasurement> measured =
        an::ui::measureImageDifference(session(), *left, *right, {});
    ASSERT_TRUE(measured.hasValue()) << measured.status().message();
    ASSERT_EQ(measured->channels.size(), 1u);
    EXPECT_EQ(measured->channels[0].samples, 2u);
    EXPECT_NEAR(measured->channels[0].meanAbsolute, 0.125, 1.0e-6);
    EXPECT_NEAR(measured->channels[0].largest, 0.25, 1.0e-6);

    const an::Result<an::ui::DifferenceMeasurement> refused =
        an::ui::measureImageDifference(session(), *left, *colour, {});
    EXPECT_FALSE(refused.hasValue());
}

} // namespace
