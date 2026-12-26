#include "HandTracking/HandRegion.hpp"
#include "HandTracking/PalmDetectionModel.hpp"
#include "Inference/Detection.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"

#include <cstddef>
#include <gtest/gtest.h>
#include <string>
#include <vector>

#ifndef DATA_PROCESSOR_MODEL_DIR_PATH
#define DATA_PROCESSOR_MODEL_DIR_PATH ""
#endif
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif

using ufeel::internal::decodeDetections;
using ufeel::internal::Letterbox;
using ufeel::internal::PALM_KEYPOINT_COUNT;
using ufeel::internal::palmAnchors;
using ufeel::internal::PalmDetection;

namespace
{

constexpr std::size_t ANCHORS = 2016;
constexpr std::size_t VALUES = 18;
constexpr float INPUT = 192.0F;
constexpr const char* MODELS = DATA_PROCESSOR_MODEL_DIR_PATH "/HandTracking";

struct RawOutputs
{
    std::vector<float> regressors = std::vector<float>(ANCHORS * VALUES, 0.0F);
    std::vector<float> scores = std::vector<float>(ANCHORS, -20.0F);

    void place(
        std::size_t anchor, float score, float offsetX, float size
    )
    {
        scores.at(anchor) = score;
        regressors.at(anchor * VALUES) = offsetX;
        regressors.at((anchor * VALUES) + 2) = size;
        regressors.at((anchor * VALUES) + 3) = size;
        regressors.at((anchor * VALUES) + 4) = 0.0F;
        regressors.at((anchor * VALUES) + 5) = size;
        regressors.at((anchor * VALUES) + 8) = 0.0F;
        regressors.at((anchor * VALUES) + 9) = -size;
    }
};

auto letterbox() -> Letterbox
{
    return {.inputSize = INPUT, .scale = 0.5F, .padding = {0.0F, 24.0F}};
}

auto decodePalms(
    const RawOutputs& outputs, const Letterbox& view = letterbox()
) -> std::vector<PalmDetection>
{
    return decodeDetections<PALM_KEYPOINT_COUNT>(
        outputs.regressors, outputs.scores, palmAnchors(), view
    );
}

} // namespace

TEST(
    PalmDetectionTest, LaysAnchorsOnBothGrids
)
{
    auto const anchors = palmAnchors();

    ASSERT_EQ(anchors.size(), ANCHORS);
    EXPECT_FLOAT_EQ(anchors.front().x, 0.5F / 24.0F);
    EXPECT_EQ(anchors.at(0), anchors.at(1));
    EXPECT_FLOAT_EQ(anchors.at(2).x, 1.5F / 24.0F);
    EXPECT_FLOAT_EQ(anchors.at(std::size_t{24} * 24 * 2).x, 0.5F / 12.0F);
    EXPECT_FLOAT_EQ(anchors.back().x, 11.5F / 12.0F);
    EXPECT_FLOAT_EQ(anchors.back().y, 11.5F / 12.0F);
}

TEST(
    PalmDetectionTest, MapsThePaddedInputBackToTheFrame
)
{
    auto const point = letterbox().toFrame({0.5F, 0.5F});

    EXPECT_FLOAT_EQ(point.x, 192.0F);
    EXPECT_FLOAT_EQ(point.y, 144.0F);
}

TEST(
    PalmDetectionTest, DecodesAConfidentAnchor
)
{
    RawOutputs outputs;
    std::size_t const anchor = (std::size_t{24} * 24 * 2) + 200;
    outputs.place(anchor, 4.0F, 0.0F, 48.0F);
    auto const anchors = palmAnchors();

    auto const palms = decodePalms(outputs);

    ASSERT_EQ(palms.size(), 1U);
    auto const& palm = palms.front();
    EXPECT_NEAR(palm.score, 0.982F, 1e-3F);
    auto const center = letterbox().toFrame(anchors.at(anchor));
    EXPECT_NEAR(palm.box.x + (palm.box.width / 2.0F), center.x, 1e-3F);
    EXPECT_NEAR(palm.box.y + (palm.box.height / 2.0F), center.y, 1e-3F);
    EXPECT_NEAR(palm.box.width, 96.0F, 1e-3F);
    EXPECT_NEAR(palm.keypoints.at(0).y - center.y, 96.0F, 1e-3F);
    EXPECT_NEAR(palm.keypoints.at(2).y - center.y, -96.0F, 1e-3F);
}

TEST(
    PalmDetectionTest, MergesOverlappingAnchorsAndKeepsSeparateHands
)
{
    RawOutputs outputs;
    outputs.place(1000, 3.0F, 0.0F, 48.0F);
    outputs.place(1001, 1.0F, 6.0F, 48.0F);
    outputs.place(100, 2.0F, 0.0F, 24.0F);
    outputs.place(1500, -1.0F, 0.0F, 48.0F);
    auto const anchors = palmAnchors();

    auto const palms = decodePalms(outputs);

    ASSERT_EQ(palms.size(), 2U);
    EXPECT_GT(palms.at(0).score, palms.at(1).score);
    auto const strongest = letterbox().toFrame(anchors.at(1000)).x;
    float const mergedCenter = palms.at(0).box.x + (palms.at(0).box.width / 2.0F);
    EXPECT_GT(mergedCenter, strongest);
    EXPECT_LT(mergedCenter, strongest + (6.0F / INPUT * INPUT / 0.5F));
}

TEST(
    PalmDetectionTest, SurvivesPalmsWithoutArea
)
{
    RawOutputs outputs;
    outputs.place(1000, 3.0F, 0.0F, 0.0F);
    outputs.place(1001, 2.0F, 0.0F, 0.0F);

    auto const palms = decodePalms(outputs);

    EXPECT_EQ(palms.size(), 2U);
}

TEST(
    PalmDetectionTest, RejectsTruncatedOutputs
)
{
    RawOutputs const complete{.scores = std::vector<float>(ANCHORS, 5.0F)};
    RawOutputs const truncated{
        .regressors = std::vector<float>(10), .scores = std::vector<float>(ANCHORS, 5.0F)};

    EXPECT_TRUE(decodePalms(truncated).empty());
    EXPECT_TRUE(decodePalms(complete, Letterbox{.scale = 0.0F}).empty());
}

TEST(
    PalmDetectionTest, FindsTheOpenHandOfTheFixture
)
{
    ufeel::internal::PalmDetectionModel model(MODELS);
    cv::Mat const frame = cv::imread(RESOURCES_DIR_PATH "/hand.jpg");
    ASSERT_FALSE(frame.empty());

    auto const palms = model.detect(frame);

    ASSERT_EQ(palms.size(), 1U);
    EXPECT_GT(palms.front().score, 0.9F);
    EXPECT_TRUE(palms.front().box.contains({300.0F, 300.0F}));
    EXPECT_NEAR(palms.front().keypoints.at(0).x, 292.0F, 30.0F);
    EXPECT_NEAR(palms.front().keypoints.at(0).y, 367.0F, 30.0F);
}

TEST(
    PalmDetectionTest, FindsNoHandWithoutOne
)
{
    ufeel::internal::PalmDetectionModel model(MODELS);
    cv::Mat const frame = cv::imread(RESOURCES_DIR_PATH "/astronaut.png");
    ASSERT_FALSE(frame.empty());

    EXPECT_TRUE(model.detect(frame).empty());
    EXPECT_TRUE(model.detect(cv::Mat()).empty());
}

TEST(
    PalmDetectionTest, NeedsItsModel
)
{
    EXPECT_ANY_THROW(ufeel::internal::PalmDetectionModel("/missing"));
}
