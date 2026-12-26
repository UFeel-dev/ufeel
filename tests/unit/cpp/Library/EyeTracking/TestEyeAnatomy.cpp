#include "EyeTracking/EyeAnatomy.hpp"
#include "EyeTracking/EyeTrackingGeometry.hpp"
#include "opencv2/core/types.hpp"

#include <cstddef>
#include <gtest/gtest.h>
#include <limits>
#include <vector>

namespace
{

constexpr double FOCAL_LENGTH = 512.0;
constexpr double SCALE = 50.0;

auto observe(
    cv::Point2d leftIris, cv::Point2d rightIris
) -> FaceObservation
{
    HeadPose const head{
        .origin = {},
        .right = {1.0, 0.0, 0.0},
        .down = {0.0, 1.0, 0.0},
        .back = {0.0, 0.0, 1.0},
        .scale = SCALE,
    };
    return {
        .view = FaceView(cv::Size(640, 480), {320.0F, 240.0F}),
        .head = head,
        .eyes =
            {EyeObservation{
                 .eyeball = {.center = {0.6, 0.0, 0.0}, .radius = 0.2},
                 .iris = cv::Point2d(30.0, 0.0) + leftIris,
                 .visibility = 1.0,
             },
             EyeObservation{
                 .eyeball = {.center = {-0.6, 0.0, 0.0}, .radius = 0.2},
                 .iris = cv::Point2d(-30.0, 0.0) + rightIris,
                 .visibility = 1.0,
             }},
        .relativeScale = SCALE / 640.0,
    };
}

} // namespace

TEST(
    EyeAnatomyTest, MeasuresEyeballsWithoutOutliers
)
{
    EXPECT_FALSE(measureEyeAnatomy({}).has_value());

    std::vector<FaceObservation> observations(9, observe({}, {}));
    observations.at(3).eyes.at(0).eyeball.center(0) = 40.0;
    observations.at(5).eyes.at(1).eyeball.radius = 9.0;
    auto const anatomy = measureEyeAnatomy(observations);
    ASSERT_TRUE(anatomy.has_value());
    EXPECT_DOUBLE_EQ(anatomy.value().eyeballs.at(0).center(0), 0.6);
    EXPECT_DOUBLE_EQ(anatomy.value().eyeballs.at(1).radius, 0.2);
}

TEST(
    EyeAnatomyTest, OneEyeAgreesWithBothEyes
)
{
    auto observation = observe({4.0, 1.0}, {-1.0, 1.0});
    auto const anatomy = measureEyeAnatomy({observation});
    ASSERT_TRUE(anatomy.has_value());
    EXPECT_GT(anatomy.value().restingYaw.at(0), 0.1);
    EXPECT_LT(anatomy.value().restingYaw.at(1), 0.0);

    auto const both = estimateBinocularGaze(observation, anatomy.value());
    ASSERT_TRUE(both.has_value());
    for (int const hidden : {0, 1})
    {
        auto wink = observation;
        wink.eyes.at(static_cast<std::size_t>(hidden)).visibility = 0.1;
        auto const single = estimateBinocularGaze(wink, anatomy.value());
        ASSERT_TRUE(single.has_value());
        EXPECT_NEAR(single.value().yaw, both.value().yaw, 1.0e-9);
    }
}

TEST(
    EyeAnatomyTest, MeasuresTheVerticalGazeFromTheEyelids
)
{
    auto observation = observe({}, {});
    for (auto& eye : observation.eyes)
    {
        eye.lidOffset = -0.12;
        eye.irisOffset = -0.04;
    }
    auto const anatomy = measureEyeAnatomy({observation});
    ASSERT_TRUE(anatomy.has_value());
    auto const pitchOf = [&]() -> double {
        return estimateBinocularGaze(observation, anatomy.value())
            .value_or(BinocularGaze{})
            .eyePitch;
    };
    EXPECT_NEAR(pitchOf(), 0.0, 1.0e-9);

    for (auto& eye : observation.eyes)
    {
        eye.lidOffset += 0.02;
    }
    double const lidOnly = pitchOf();
    EXPECT_GT(lidOnly, 0.1);
    for (auto& eye : observation.eyes)
    {
        eye.irisOffset += 0.01;
    }
    EXPECT_GT(pitchOf(), lidOnly);
}

TEST(
    EyeAnatomyTest, ReportsNoGazeWithoutAUsableEye
)
{
    auto observation = observe({}, {});
    auto const anatomy = measureEyeAnatomy({observation});
    ASSERT_TRUE(anatomy.has_value());
    observation.eyes.at(0).visibility = std::numeric_limits<double>::quiet_NaN();
    observation.eyes.at(1).iris.x = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(estimateBinocularGaze(observation, anatomy.value()).has_value());
}

TEST(
    EyeAnatomyTest, TracksTheAverageUntilReset
)
{
    EyeAnatomyTracker tracker;
    auto observation = observe({3.0, 0.0}, {-3.0, 0.0});
    tracker.update(observation);
    observation.eyes.at(0).eyeball.radius = 0.3;
    auto const averaged = tracker.update(observation);
    EXPECT_NEAR(averaged.eyeballs.at(0).radius, 0.25, 1.0e-9);
    EXPECT_GT(averaged.restingYaw.at(0), 0.1);
    EXPECT_DOUBLE_EQ(averaged.restingYaw.at(1), -averaged.restingYaw.at(0));

    tracker.reset();
    EXPECT_NEAR(tracker.update(observation).eyeballs.at(0).radius, 0.3, 1.0e-9);
}
