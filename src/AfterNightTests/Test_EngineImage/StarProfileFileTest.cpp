// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include <AfterNightEngine/IO/StarProfileFile.h>

#include <AfterNightEngine/Core/ErrorCode.h>
#include <AfterNightEngine/Runtime/EngineContext.h>
#include <AfterNightEngine/Runtime/ExecutionContext.h>

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
class StarProfileFileTest : public testing::Test
{
protected:
    void SetUp() override
    {
        directory = std::filesystem::temp_directory_path() /
                    ("an-star-profile-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        ASSERT_TRUE(std::filesystem::create_directory(directory));
        engine = std::move(*an::EngineContext::create({.maxConcurrency = 2u}));
        execution = std::move(*an::ExecutionContext::create(engine, {.maxConcurrency = 1u}));
    }

    void TearDown() override
    {
        execution = {};
        EXPECT_TRUE(engine.shutdown().ok());
        std::error_code error;
        const auto root = std::filesystem::weakly_canonical(directory, error);
        ASSERT_FALSE(error);
        ASSERT_EQ(root.parent_path(), std::filesystem::weakly_canonical(std::filesystem::temp_directory_path()));
        std::filesystem::remove_all(root, error);
        EXPECT_FALSE(error) << error.message();
    }

    static std::string utf8(const std::filesystem::path& path)
    {
        const auto text = path.u8string();
        return {reinterpret_cast<const char*>(text.data()), text.size()};
    }

    static void writeText(const std::filesystem::path& path, std::string_view text)
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    std::filesystem::path directory;
    an::EngineContext engine;
    an::ExecutionContext execution;
};

// A document states its schema by its version alone: the writer stamps version 2 and names no engine, and a document
// that names an engine - as every earlier star profiler's did, the first one's in any of its forms and the second
// one's with the very fields this schema reads - is one this engine does not read, whatever its file is called, as
// text or as a file.
TEST_F(StarProfileFileTest, RefusesTheDocumentsOfEarlierProfilers)
{
    const an::Result<std::string> written = an::writeStarProfileDocument(an::StarProfileDocument{});
    ASSERT_TRUE(written.hasValue()) << written.status().message();
    EXPECT_NE(written->find("\"version\": 2"), std::string::npos) << *written;
    EXPECT_EQ(written->find("\"engine\""), std::string::npos) << *written;
    ASSERT_TRUE(an::parseStarProfileDocument(*written).hasValue());

    // The same document as an earlier profiler wrote it: its fields and version, and the profiler's name.
    std::string named = *written;
    const std::string object = "\"stars_profile\": {";
    const std::size_t at = named.find(object);
    ASSERT_NE(at, std::string::npos) << named;
    named.insert(at + object.size(), "\"engine\": \"v2\", ");

    const std::array<std::string, 4u> documents{
        R"({"stars_profile":{"engine":"v1","version":1,"params":{},"global":{},"stars":[]}})",
        R"({"stars_profile":{"engine":"v1","params":{},"global":{},"stars":[]}})",
        R"({"stars_profile":{"version":1,"params":{},"global":{},"stars":[]}})", named};
    for (std::size_t index = 0u; index < documents.size(); ++index)
    {
        SCOPED_TRACE(documents[index]);
        EXPECT_EQ(an::parseStarProfileDocument(documents[index]).status().code(), an::ErrorCode::Unsupported);
        const auto path = directory / ("earlier-" + std::to_string(index) + ".anstars");
        writeText(path, documents[index]);
        EXPECT_EQ(an::readStarProfileFile(execution, utf8(path)).status().code(), an::ErrorCode::Unsupported);
    }
}

TEST_F(StarProfileFileTest, RoundTripRetainsPsfPhotometryAstrometryAndChannelStatistics)
{
    an::StarProfileDocument data;
    data.parameters.radius = 7;
    data.parameters.sigma = 2.2;
    data.parameters.roundness = 0.63;
    data.parameters.focalLength = 550.0;
    data.parameters.pixelSizeX = 3.76;
    data.parameters.convergence = 4;
    data.parameters.relaxChecks = true;
    data.parameters.profile = an::PersistedPsfModel::MoffatFreeBeta;
    data.parameters.minimumBeta = 1.7;
    data.parameters.minimumAmplitude = 0.01;
    data.parameters.maximumAmplitude = 0.9;
    data.parameters.maximumRoundness = 0.8;
    data.global.fullWidth = 3.4;
    data.global.roundness = 0.91;
    data.global.quality = 8.0;
    data.global.signalToNoise = 22.0;
    data.global.background = 0.02;
    data.global.backgroundNoise = 0.003;
    data.global.medianAbsoluteDeviation = 0.002;
    data.global.robustScale = 0.0025;
    data.global.zeroPointG = 25.1;
    data.global.zeroPointError = 0.04;
    data.global.catalogMatchedCount = 17u;
    data.global.limitingMagnitude = 18.2;
    data.global.channelCount = 3u;
    data.global.channelBackgroundNoise = {0.1, 0.2, 0.3};
    data.global.channelMedianAbsoluteDeviation = {0.4, 0.5, 0.6};
    data.global.channelRobustScale = {0.7, 0.8, 0.9};
    an::StarProfileStar star;
    star.name = "Gaia DR3 123";
    star.psf = {.background = 1.0,
                .amplitude = 2.0,
                .centreX = 3.0,
                .centreY = 4.0,
                .scaleX = 5.0,
                .scaleY = 6.0,
                .fullWidthX = 7.0,
                .fullWidthY = 8.0,
                .fullWidthXArcseconds = 9.0,
                .fullWidthYArcseconds = 10.0,
                .angle = 11.0,
                .residualRootMeanSquare = 12.0,
                .saturation = 13.0,
                .boxRadius = 14,
                .saturated = true,
                .beta = 15.0,
                .profile = an::PersistedPsfModel::MoffatFixedBeta};
    star.position = {.x = 16.0, .y = 17.0};
    star.photometry = {.magnitude = 18.0,
                       .backgroundMagnitude = 19.0,
                       .magnitudeError = 20.0,
                       .backgroundMagnitudeError = 21.0,
                       .signalToNoise = 22.0,
                       .valid = true,
                       .colorIndexBv = 23.0};
    star.uncertainty = {.background = 24.0,
                        .amplitude = 25.0,
                        .centreX = 26.0,
                        .centreY = 27.0,
                        .scaleX = 28.0,
                        .scaleY = 29.0,
                        .angle = 30.0,
                        .beta = 31.0};
    star.astrometry = {.channel = 2,
                       .units = "deg",
                       .rightAscension = 32.0,
                       .declination = 33.0,
                       .hasWorldCoordinates = true,
                       .catalogId = "123",
                       .catalogMagnitudeG = 34.0,
                       .catalogMagnitudeBp = 35.0,
                       .catalogMagnitudeRp = 36.0,
                       .colorIndexBpRp = 37.0,
                       .matchSeparationArcseconds = 38.0,
                       .hasCatalogMatch = true};
    star.metrics = {.roundness = 39.0, .circularity = 40.0, .fullWidth = 41.0};
    data.stars.push_back(star);
    const auto path = utf8(directory / u8"星-profile.anything");

    auto report = an::writeStarProfileFile(engine, execution, {.destinationPath = path}, data);
    ASSERT_TRUE(report.hasValue()) << report.status().message();
    EXPECT_GT(report->bytesWritten, 0u);
    auto loaded = an::readStarProfileFile(execution, path);
    ASSERT_TRUE(loaded.hasValue()) << loaded.status().message();
    const an::StarProfileDocument* read = &*loaded;
    ASSERT_EQ(read->stars.size(), 1u);
    EXPECT_EQ(read->parameters.radius, data.parameters.radius);
    EXPECT_DOUBLE_EQ(read->parameters.sigma, data.parameters.sigma);
    EXPECT_DOUBLE_EQ(read->parameters.roundness, data.parameters.roundness);
    EXPECT_DOUBLE_EQ(read->parameters.focalLength, data.parameters.focalLength);
    EXPECT_DOUBLE_EQ(read->parameters.pixelSizeX, data.parameters.pixelSizeX);
    EXPECT_EQ(read->parameters.convergence, data.parameters.convergence);
    EXPECT_EQ(read->parameters.relaxChecks, data.parameters.relaxChecks);
    EXPECT_EQ(read->parameters.profile, an::PersistedPsfModel::MoffatFreeBeta);
    EXPECT_DOUBLE_EQ(read->parameters.minimumBeta, data.parameters.minimumBeta);
    EXPECT_DOUBLE_EQ(read->parameters.minimumAmplitude, data.parameters.minimumAmplitude);
    EXPECT_DOUBLE_EQ(read->parameters.maximumAmplitude, data.parameters.maximumAmplitude);
    EXPECT_DOUBLE_EQ(read->parameters.maximumRoundness, data.parameters.maximumRoundness);
    EXPECT_DOUBLE_EQ(read->global.fullWidth, data.global.fullWidth);
    EXPECT_DOUBLE_EQ(read->global.roundness, data.global.roundness);
    EXPECT_DOUBLE_EQ(read->global.quality, data.global.quality);
    EXPECT_DOUBLE_EQ(read->global.signalToNoise, data.global.signalToNoise);
    EXPECT_DOUBLE_EQ(read->global.background, data.global.background);
    EXPECT_DOUBLE_EQ(read->global.backgroundNoise, data.global.backgroundNoise);
    EXPECT_DOUBLE_EQ(read->global.medianAbsoluteDeviation, data.global.medianAbsoluteDeviation);
    EXPECT_DOUBLE_EQ(read->global.robustScale, data.global.robustScale);
    EXPECT_DOUBLE_EQ(read->global.zeroPointG, 25.1);
    EXPECT_DOUBLE_EQ(read->global.zeroPointError, data.global.zeroPointError);
    EXPECT_EQ(read->global.catalogMatchedCount, 17u);
    EXPECT_DOUBLE_EQ(read->global.limitingMagnitude, data.global.limitingMagnitude);
    EXPECT_EQ(read->global.channelCount, data.global.channelCount);
    EXPECT_EQ(read->global.channelBackgroundNoise, data.global.channelBackgroundNoise);
    EXPECT_EQ(read->global.channelMedianAbsoluteDeviation, data.global.channelMedianAbsoluteDeviation);
    EXPECT_EQ(read->global.channelRobustScale, data.global.channelRobustScale);
    const auto& actual = read->stars.front();
    EXPECT_EQ(actual.name, star.name);
    EXPECT_DOUBLE_EQ(actual.psf.background, star.psf.background);
    EXPECT_DOUBLE_EQ(actual.psf.amplitude, star.psf.amplitude);
    EXPECT_DOUBLE_EQ(actual.psf.centreX, star.psf.centreX);
    EXPECT_DOUBLE_EQ(actual.psf.centreY, star.psf.centreY);
    EXPECT_DOUBLE_EQ(actual.psf.scaleX, star.psf.scaleX);
    EXPECT_DOUBLE_EQ(actual.psf.scaleY, star.psf.scaleY);
    EXPECT_DOUBLE_EQ(actual.psf.fullWidthX, star.psf.fullWidthX);
    EXPECT_DOUBLE_EQ(actual.psf.fullWidthY, star.psf.fullWidthY);
    EXPECT_DOUBLE_EQ(actual.psf.fullWidthXArcseconds, star.psf.fullWidthXArcseconds);
    EXPECT_DOUBLE_EQ(actual.psf.fullWidthYArcseconds, star.psf.fullWidthYArcseconds);
    EXPECT_DOUBLE_EQ(actual.psf.angle, star.psf.angle);
    EXPECT_DOUBLE_EQ(actual.psf.residualRootMeanSquare, star.psf.residualRootMeanSquare);
    EXPECT_DOUBLE_EQ(actual.psf.saturation, star.psf.saturation);
    EXPECT_EQ(actual.psf.boxRadius, star.psf.boxRadius);
    EXPECT_EQ(actual.psf.saturated, star.psf.saturated);
    EXPECT_DOUBLE_EQ(actual.psf.beta, star.psf.beta);
    EXPECT_EQ(actual.psf.profile, an::PersistedPsfModel::MoffatFixedBeta);
    EXPECT_DOUBLE_EQ(actual.position.x, star.position.x);
    EXPECT_DOUBLE_EQ(actual.position.y, star.position.y);
    EXPECT_DOUBLE_EQ(actual.photometry.magnitude, star.photometry.magnitude);
    EXPECT_DOUBLE_EQ(actual.photometry.backgroundMagnitude, star.photometry.backgroundMagnitude);
    EXPECT_DOUBLE_EQ(actual.photometry.magnitudeError, star.photometry.magnitudeError);
    EXPECT_DOUBLE_EQ(actual.photometry.backgroundMagnitudeError, star.photometry.backgroundMagnitudeError);
    EXPECT_DOUBLE_EQ(actual.photometry.signalToNoise, star.photometry.signalToNoise);
    EXPECT_EQ(actual.photometry.valid, star.photometry.valid);
    EXPECT_DOUBLE_EQ(actual.photometry.colorIndexBv, star.photometry.colorIndexBv);
    EXPECT_DOUBLE_EQ(actual.uncertainty.background, star.uncertainty.background);
    EXPECT_DOUBLE_EQ(actual.uncertainty.amplitude, star.uncertainty.amplitude);
    EXPECT_DOUBLE_EQ(actual.uncertainty.centreX, star.uncertainty.centreX);
    EXPECT_DOUBLE_EQ(actual.uncertainty.centreY, star.uncertainty.centreY);
    EXPECT_DOUBLE_EQ(actual.uncertainty.scaleX, star.uncertainty.scaleX);
    EXPECT_DOUBLE_EQ(actual.uncertainty.scaleY, star.uncertainty.scaleY);
    EXPECT_DOUBLE_EQ(actual.uncertainty.angle, star.uncertainty.angle);
    EXPECT_DOUBLE_EQ(actual.uncertainty.beta, star.uncertainty.beta);
    EXPECT_EQ(actual.astrometry.channel, star.astrometry.channel);
    EXPECT_EQ(actual.astrometry.units, star.astrometry.units);
    EXPECT_DOUBLE_EQ(actual.astrometry.rightAscension, star.astrometry.rightAscension);
    EXPECT_DOUBLE_EQ(actual.astrometry.declination, star.astrometry.declination);
    EXPECT_EQ(actual.astrometry.hasWorldCoordinates, star.astrometry.hasWorldCoordinates);
    EXPECT_EQ(actual.astrometry.catalogId, star.astrometry.catalogId);
    EXPECT_DOUBLE_EQ(actual.astrometry.catalogMagnitudeG, star.astrometry.catalogMagnitudeG);
    EXPECT_DOUBLE_EQ(actual.astrometry.catalogMagnitudeBp, star.astrometry.catalogMagnitudeBp);
    EXPECT_DOUBLE_EQ(actual.astrometry.catalogMagnitudeRp, star.astrometry.catalogMagnitudeRp);
    EXPECT_DOUBLE_EQ(actual.astrometry.colorIndexBpRp, star.astrometry.colorIndexBpRp);
    EXPECT_DOUBLE_EQ(actual.astrometry.matchSeparationArcseconds, star.astrometry.matchSeparationArcseconds);
    EXPECT_EQ(actual.astrometry.hasCatalogMatch, star.astrometry.hasCatalogMatch);
    EXPECT_DOUBLE_EQ(actual.metrics.roundness, star.metrics.roundness);
    EXPECT_DOUBLE_EQ(actual.metrics.circularity, star.metrics.circularity);
    EXPECT_DOUBLE_EQ(actual.metrics.fullWidth, star.metrics.fullWidth);
}

TEST_F(StarProfileFileTest, BoundsMalformedSchemasAndInvalidRequestsAreRefused)
{
    an::StarProfileDocument twoStars;
    twoStars.stars.resize(2u);
    const auto tooMany = utf8(directory / "too-many.anstars");
    ASSERT_TRUE(an::writeStarProfileFile(engine, execution, {.destinationPath = tooMany}, twoStars).hasValue());
    auto count = an::readStarProfileFile(execution, tooMany, {.maximumStars = 1u});
    EXPECT_EQ(count.status().code(), an::ErrorCode::LimitExceeded);
    EXPECT_EQ(an::writeStarProfileDocument(twoStars, {.maximumStars = 1u}).status().code(),
              an::ErrorCode::LimitExceeded);

    const auto wrong = directory / "wrong.anstars";
    writeText(wrong, R"({"stars_profile":{"engine":"v3","version":3,"params":{},"global":{}}})");
    EXPECT_EQ(an::readStarProfileFile(execution, utf8(wrong)).status().code(), an::ErrorCode::Unsupported);

    const auto malformed = directory / "malformed.anstars";
    writeText(malformed, "{not json");
    EXPECT_EQ(an::readStarProfileFile(execution, utf8(malformed)).status().code(), an::ErrorCode::InvalidData);

    const auto incomplete = directory / "incomplete.anstars";
    writeText(incomplete, R"({"stars_profile":{"version":2,"params":{},"global":{}}})");
    EXPECT_EQ(an::readStarProfileFile(execution, utf8(incomplete)).status().code(), an::ErrorCode::InvalidData);

    const an::StarProfileDocument valid{};
    const auto invalidPath = utf8(directory / "invalid.anstars");
    an::StarProfileWriteRequest invalidRequest{.destinationPath = invalidPath};
    invalidRequest.durability = static_cast<an::StarProfileDurability>(99);
    EXPECT_EQ(an::writeStarProfileFile(engine, execution, invalidRequest, valid).status().code(),
              an::ErrorCode::InvalidArgument);
}
} // namespace
