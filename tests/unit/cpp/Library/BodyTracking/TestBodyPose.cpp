#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyPose.hpp"
#include "BodyTracking/BodyRegion.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "Library/BodyTracking/Signaller.hpp"
#include "opencv2/core/types.hpp"

#include <cstddef>
#include <gtest/gtest.h>
#include <numbers>
#include <vector>

using signaller::standing;
using ufeel::internal::describeBody;
namespace body = ufeel::internal::body;

namespace
{

[[nodiscard]] auto chest() -> cv::Point2f
{
    return {320.0F, 200.0F};
}

[[nodiscard]] auto frameSize() -> cv::Size
{
    return {640, 480};
}

class BodyArmAngleTest : public testing::TestWithParam<float>
{
};

} // namespace

TEST_P(
    BodyArmAngleTest, MeasuresBothArmsTheSameWay
)
{
    float const angle = GetParam();

    auto const result = describeBody(standing(chest(), angle, angle), frameSize());

    EXPECT_NEAR(result.leftArm.angle, angle, 0.1F);
    EXPECT_NEAR(result.rightArm.angle, angle, 0.1F);
    EXPECT_NEAR(result.leftArm.bend, 0.0F, 0.1F);
    EXPECT_FLOAT_EQ(result.leftArm.visibility, 0.9F);
}

INSTANTIATE_TEST_SUITE_P(
    EveryDirection,
    BodyArmAngleTest,
    testing::Values(-45.0F, 0.0F, 45.0F, 90.0F, 135.0F, 180.0F, 225.0F)
);

TEST(
    BodyPoseTest, PlacesTheShouldersOnTheMirroredPicture
)
{
    auto const result = describeBody(standing({160.0F, 240.0F}, 0.0F, 0.0F), frameSize());

    EXPECT_NEAR(result.positionX, 0.75F, 1e-4F);
    EXPECT_NEAR(result.positionY, 0.5F, 1e-4F);
    EXPECT_NEAR(result.lean, 0.0F, 1e-4F);
    EXPECT_FLOAT_EQ(result.presence, 0.95F);
    EXPECT_FLOAT_EQ(result.landmarks.at(body::NOSE).x, 0.25F);
    EXPECT_NEAR(result.box.x, 80.0F / 640.0F, 1e-4F);
    EXPECT_NEAR(result.box.width, 160.0F / 640.0F, 1e-4F);
}

TEST(
    BodyPoseTest, LeansTowardThePlayersRight
)
{
    auto observation = standing(chest(), 0.0F, 0.0F);
    observation.image.at(body::RIGHT_SHOULDER).y += signaller::SHOULDERS;

    EXPECT_NEAR(describeBody(observation, frameSize()).lean, 45.0F, 0.1F);
}

TEST(
    BodyPoseTest, UsesTheElbowWhenTheWristIsHidden
)
{
    auto observation = standing(chest(), 90.0F, 90.0F);
    observation.image.at(body::LEFT_WRIST) = {0.0F, 0.0F, 0.0F};
    observation.visibility.at(body::LEFT_WRIST) = 0.2F;
    observation.visibility.at(body::LEFT_ELBOW) = 0.7F;

    auto const arm = describeBody(observation, frameSize()).leftArm;

    EXPECT_NEAR(arm.angle, 90.0F, 0.1F);
    EXPECT_FLOAT_EQ(arm.visibility, 0.7F);
}

TEST(
    BodyPoseTest, UsesTheElbowWhenTheArmPointsAtTheCamera
)
{
    auto observation = standing(chest(), 90.0F, 90.0F);
    observation.image.at(body::LEFT_WRIST) =
        observation.image.at(body::LEFT_SHOULDER) + cv::Point3f(0.0F, -20.0F, 0.0F);

    EXPECT_NEAR(describeBody(observation, frameSize()).leftArm.angle, 90.0F, 0.1F);
}

TEST(
    BodyPoseTest, MeasuresTheElbowBend
)
{
    auto observation = standing(chest(), 90.0F, 90.0F);
    observation.world.at(body::LEFT_WRIST) =
        observation.world.at(body::LEFT_ELBOW) + cv::Point3f(0.0F, -0.2F, 0.0F);
    observation.world.at(body::RIGHT_WRIST) = observation.world.at(body::RIGHT_ELBOW);

    auto const result = describeBody(observation, frameSize());

    EXPECT_NEAR(result.leftArm.bend, 90.0F, 0.1F);
    EXPECT_FLOAT_EQ(result.rightArm.bend, 0.0F);
}

TEST(
    BodyPoseTest, HasNoBoxWhenNothingIsVisible
)
{
    auto observation = standing(chest(), 0.0F, 0.0F);
    observation.visibility.fill(0.1F);

    auto const box = describeBody(observation, frameSize()).box;

    EXPECT_FLOAT_EQ(box.width, 0.0F);
    EXPECT_FLOAT_EQ(box.height, 0.0F);
}

TEST(
    BodyPoseTest, TellsWhereToMove
)
{
    auto const feedbackAt = [](cv::Point2f at, cv::Size frame) -> unsigned {
        return describeBody(standing(at, 0.0F, 0.0F), frame).feedback;
    };

    EXPECT_EQ(feedbackAt(chest(), frameSize()), 0U);
    EXPECT_EQ(feedbackAt({120.0F, 130.0F}, {240, 480}), BodyFeedbackTooClose);
    EXPECT_EQ(feedbackAt({1920.0F, 1080.0F}, {3840, 2160}), BodyFeedbackTooFar);
    EXPECT_EQ(feedbackAt({600.0F, 200.0F}, frameSize()), BodyFeedbackLeftEdge);
    EXPECT_EQ(feedbackAt({40.0F, 200.0F}, frameSize()), BodyFeedbackRightEdge);
    EXPECT_EQ(feedbackAt({320.0F, 100.0F}, frameSize()), BodyFeedbackTopEdge);
    EXPECT_EQ(feedbackAt({320.0F, 475.0F}, frameSize()), BodyFeedbackBottomEdge);
}

TEST(
    BodyRegionTest, FramesTheBodyAroundTheHips
)
{
    auto const upright = ufeel::internal::regionAround({300.0F, 400.0F}, {300.0F, 200.0F});
    EXPECT_FLOAT_EQ(upright.center.x, 300.0F);
    EXPECT_FLOAT_EQ(upright.size, 500.0F);
    EXPECT_NEAR(upright.angle, 0.0F, 1e-5F);

    auto const lying = ufeel::internal::regionAround({300.0F, 400.0F}, {500.0F, 400.0F});
    EXPECT_NEAR(lying.angle, std::numbers::pi_v<float> * 0.5F, 1e-5F);
}

TEST(
    BodyHeatmapTest, MovesAPointToTheConfidentCells
)
{
    constexpr std::size_t size = 64;
    constexpr std::size_t points = 39;
    std::vector<float> heatmap(size * size * points, -20.0F);
    auto const cell = [&](std::size_t x, std::size_t y) -> float& {
        return heatmap.at((((y * size) + x) * points) + 5);
    };
    cell(34, 30) = 8.0F;
    cell(60, 60) = 8.0F;

    auto const refined = ufeel::internal::refineWithHeatmap({0.5F, 0.5F}, heatmap, 5);
    EXPECT_NEAR(refined.x, 34.0F / 64.0F, 1e-3F);
    EXPECT_NEAR(refined.y, 30.0F / 64.0F, 1e-3F);

    auto const uncertain = ufeel::internal::refineWithHeatmap({0.1F, 0.1F}, heatmap, 5);
    EXPECT_FLOAT_EQ(uncertain.x, 0.1F);
    auto const outside = ufeel::internal::refineWithHeatmap({1.2F, 0.5F}, heatmap, 5);
    EXPECT_FLOAT_EQ(outside.x, 1.2F);
}
