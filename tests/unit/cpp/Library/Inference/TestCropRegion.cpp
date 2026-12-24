#include "Inference/CropRegion.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <gtest/gtest.h>
#include <limits>
#include <numbers>

using ufeel::internal::CropRegion;

namespace
{

auto blueAt(
    const cv::Mat& image, int row, int column
) -> int
{
    cv::Mat blue;
    cv::extractChannel(image, blue, 0);
    return blue.at<unsigned char>(row, column);
}

constexpr float QUARTER_TURN = std::numbers::pi_v<float> / 2.0F;
constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();

} // namespace

TEST(
    CropRegionTest, IsEmptyWithoutASizeOrAFinitePlace
)
{
    EXPECT_TRUE(CropRegion{}.empty());
    EXPECT_TRUE((CropRegion{.center = {1.0F, 1.0F}, .size = NOT_A_NUMBER}).empty());
    EXPECT_TRUE((CropRegion{.center = {NOT_A_NUMBER, 1.0F}, .size = 10.0F}).empty());
    EXPECT_TRUE((CropRegion{.center = {1.0F, NOT_A_NUMBER}, .size = 10.0F}).empty());
    EXPECT_TRUE((CropRegion{.center = {}, .size = 10.0F, .angle = NOT_A_NUMBER}).empty());
    EXPECT_FALSE((CropRegion{.center = {1.0F, 1.0F}, .size = 10.0F}).empty());
}

TEST(
    CropRegionTest, AnEmptyRegionHasNoBoundsAndNoCrop
)
{
    cv::Mat const frame(20, 20, CV_8UC3, cv::Scalar::all(255));
    CropRegion const region{.center = {10.0F, 10.0F}, .size = 10.0F};

    EXPECT_EQ(CropRegion{}.boundingRect(), cv::Rect2f());
    EXPECT_TRUE(CropRegion{}.crop(frame, 8).empty());
    EXPECT_TRUE(region.crop(cv::Mat(), 8).empty());
    EXPECT_TRUE(region.imageToCrop({0, 8}).empty());
    EXPECT_TRUE(region.imageToCrop({8, 0}).empty());
}

TEST(
    CropRegionTest, BoundsATurnedSquare
)
{
    CropRegion const region{.center = {50.0F, 50.0F}, .size = 10.0F, .angle = QUARTER_TURN / 2.0F};

    auto const bounds = region.boundingRect();

    EXPECT_NEAR(bounds.width, 10.0F * std::numbers::sqrt2_v<float>, 1e-2F);
    EXPECT_NEAR(bounds.x + (bounds.width / 2.0F), 50.0F, 1e-2F);
}

TEST(
    CropRegionTest, CropsAroundItsCenterAndFillsTheOutsideInBlack
)
{
    cv::Mat const frame(100, 100, CV_8UC3, cv::Scalar::all(0));
    frame(cv::Rect(0, 0, 50, 100)).setTo(cv::Scalar::all(200));

    auto const inside = CropRegion{.center = {50.0F, 50.0F}, .size = 40.0F}.crop(frame, 40);
    auto const outside = CropRegion{.center = {0.0F, 50.0F}, .size = 40.0F}.crop(frame, 40);

    EXPECT_EQ(inside.size(), cv::Size(40, 40));
    EXPECT_EQ(blueAt(inside, 20, 5), 200);
    EXPECT_EQ(blueAt(inside, 20, 35), 0);
    EXPECT_EQ(blueAt(outside, 20, 5), 0);
    EXPECT_EQ(blueAt(outside, 20, 35), 200);
}

TEST(
    CropRegionTest, BringsAPointOfTheCropBackToTheFrame
)
{
    CropRegion const region{.center = {60.0F, 40.0F}, .size = 20.0F, .angle = QUARTER_TURN};
    cv::Mat const frame(100, 100, CV_8UC3, cv::Scalar::all(0));
    cv::Point3f const corner(0.75F, 0.25F, 0.5F);

    auto const inFrame = region.toFrame(corner);
    frame(cv::Rect(static_cast<int>(inFrame.x) - 1, static_cast<int>(inFrame.y) - 1, 3, 3))
        .setTo(cv::Scalar::all(255));

    EXPECT_NEAR(inFrame.x, 65.0F, 1e-3F);
    EXPECT_NEAR(inFrame.y, 45.0F, 1e-3F);
    EXPECT_NEAR(inFrame.z, 10.0F, 1e-3F);
    EXPECT_EQ(blueAt(region.crop(frame, 40), 10, 30), 255);
}

TEST(
    CropRegionTest, KeepsAnglesWithinHalfATurn
)
{
    EXPECT_NEAR(ufeel::internal::normalizeRadians(5.0F * QUARTER_TURN), QUARTER_TURN, 1e-5F);
    EXPECT_NEAR(ufeel::internal::normalizeRadians(-5.0F * QUARTER_TURN), -QUARTER_TURN, 1e-5F);
}

TEST(
    CropRegionTest, MeasuresHowMuchTwoBoxesOverlap
)
{
    cv::Rect2f const box(0.0F, 0.0F, 10.0F, 10.0F);

    EXPECT_FLOAT_EQ(ufeel::internal::intersectionOverUnion(box, box), 1.0F);
    EXPECT_FLOAT_EQ(
        ufeel::internal::intersectionOverUnion(box, {5.0F, 0.0F, 10.0F, 10.0F}), 1.0F / 3.0F
    );
    EXPECT_FLOAT_EQ(ufeel::internal::intersectionOverUnion(box, {20.0F, 0.0F, 5.0F, 5.0F}), 0.0F);
    EXPECT_FLOAT_EQ(ufeel::internal::intersectionOverUnion({}, {}), 0.0F);
}
