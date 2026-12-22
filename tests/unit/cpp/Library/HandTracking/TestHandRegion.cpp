#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandRegion.hpp"
#include "Inference/CropRegion.hpp"
#include "Library/HandTracking/HandPose.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <gtest/gtest.h>
#include <numbers>
#include <vector>

using ufeel::internal::CropRegion;
using ufeel::internal::PalmDetection;
using ufeel::internal::regionFromLandmarks;
using ufeel::internal::regionFromPalm;

namespace
{

constexpr float HALF_PI = std::numbers::pi_v<float> / 2.0F;

auto palm(
    cv::Point2f wrist, cv::Point2f fingers
) -> PalmDetection
{
    PalmDetection detection;
    detection.score = 0.9F;
    detection.box = {80.0F, 80.0F, 40.0F, 40.0F};
    detection.keypoints.at(0) = wrist;
    detection.keypoints.at(2) = fingers;
    return detection;
}

auto mapPoint(
    const cv::Mat& transform, cv::Point2f point
) -> cv::Point2f
{
    std::vector<cv::Point2f> mapped;
    cv::transform(std::vector<cv::Point2f>{point}, mapped, transform);
    return mapped.front();
}

} // namespace

TEST(
    HandRegionTest, GrowsAnUprightPalmTowardTheFingers
)
{
    auto const region = regionFromPalm(palm({100.0F, 120.0F}, {100.0F, 80.0F}));

    EXPECT_NEAR(region.angle, 0.0F, 1e-5F);
    EXPECT_NEAR(region.size, 104.0F, 1e-3F);
    EXPECT_NEAR(region.center.x, 100.0F, 1e-3F);
    EXPECT_NEAR(region.center.y, 80.0F, 1e-3F);
}

TEST(
    HandRegionTest, TurnsWithTheHand
)
{
    auto const region = regionFromPalm(palm({80.0F, 100.0F}, {120.0F, 100.0F}));

    EXPECT_NEAR(region.angle, HALF_PI, 1e-5F);
    EXPECT_NEAR(region.center.x, 120.0F, 1e-3F);
    EXPECT_NEAR(region.center.y, 100.0F, 1e-3F);
}

TEST(
    HandRegionTest, RejectsAnEmptyPalm
)
{
    EXPECT_TRUE(regionFromPalm(PalmDetection{}).empty());
    EXPECT_TRUE(CropRegion{}.empty());
    EXPECT_TRUE(CropRegion{}.imageToCrop({224, 224}).empty());
    EXPECT_EQ(CropRegion{}.boundingRect(), cv::Rect2f());
}

TEST(
    HandRegionTest, FramesTheWholeHandFromItsLandmarks
)
{
    auto const points = hand_pose::image(hand_pose::Pose::Open, {320.0F, 400.0F}, 80.0F);
    auto const region = regionFromLandmarks(points);

    EXPECT_NEAR(region.angle, 0.0F, 0.02F);
    EXPECT_GT(region.size, 2.0F * 80.0F * 1.4F);
    auto const box = region.boundingRect();
    for (auto const& point : points)
    {
        EXPECT_TRUE(box.contains({point.x, point.y}));
    }
}

TEST(
    HandRegionTest, RejectsCollapsedLandmarks
)
{
    ufeel::internal::HandPoints points{};
    points.fill({5.0F, 5.0F, 0.0F});

    EXPECT_TRUE(regionFromLandmarks(points).empty());
}

TEST(
    HandRegionTest, CropsWithTheFingersUp
)
{
    CropRegion const region{.center = {100.0F, 100.0F}, .size = 50.0F, .angle = HALF_PI};
    auto const transform = region.imageToCrop({224, 224});

    auto const center = mapPoint(transform, {100.0F, 100.0F});
    EXPECT_NEAR(center.x, 112.0F, 1e-3F);
    EXPECT_NEAR(center.y, 112.0F, 1e-3F);
    auto const fingers = mapPoint(transform, {120.0F, 100.0F});
    EXPECT_NEAR(fingers.x, 112.0F, 1e-3F);
    EXPECT_NEAR(fingers.y, 112.0F - (20.0F * 224.0F / 50.0F), 1e-3F);
}

TEST(
    HandRegionTest, MeasuresOverlap
)
{
    cv::Rect2f const box(0.0F, 0.0F, 10.0F, 10.0F);

    EXPECT_FLOAT_EQ(ufeel::internal::intersectionOverUnion(box, box), 1.0F);
    EXPECT_FLOAT_EQ(ufeel::internal::intersectionOverUnion(box, {20.0F, 0.0F, 10.0F, 10.0F}), 0.0F);
    EXPECT_FLOAT_EQ(
        ufeel::internal::intersectionOverUnion(box, {5.0F, 0.0F, 10.0F, 10.0F}), 1.0F / 3.0F
    );
    EXPECT_FLOAT_EQ(ufeel::internal::intersectionOverUnion({}, {}), 0.0F);
}
