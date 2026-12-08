#include "EyeTracking/IrisDetection/DetectionPostProcess.hpp"
#include "EyeTracking/IrisDetection/FaceDetection.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"
#include "opencv2/imgproc.hpp"

#include <cmath>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef MODEL_DIR_PATH
#define MODEL_DIR_PATH ""
#endif
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif

namespace
{

class TestFaceDetection : public ::testing::Test
{
protected:

    void SetUp() override
    {
        detector_ = std::make_unique<my::FaceDetection>(MODEL_DIR_PATH);
    }

    [[nodiscard]] static auto createImage(
        int width = 640, int height = 480, int type = CV_8UC3
    ) -> cv::Mat
    {
        return {height, width, type, cv::Scalar(100, 150, 200, 255)};
    }

    std::unique_ptr<my::FaceDetection> detector_;
};

class TestableFaceDetection final : public my::FaceDetection
{
public:

    explicit TestableFaceDetection(
        my::Detection detection
    )
        : my::FaceDetection(MODEL_DIR_PATH)
        , detection_(detection)
    {
    }

protected:

    [[nodiscard]] auto detectFace(
        const std::vector<float>& regressor, const std::vector<float>& classificator
    ) const -> my::Detection override
    {
        static_cast<void>(regressor);
        static_cast<void>(classificator);
        return detection_;
    }

private:

    my::Detection detection_;
};

} // namespace

TEST_F(
    TestFaceDetection, ConstructorSucceedsWithValidModel
)
{
    EXPECT_NE(detector_, nullptr);
}

TEST_F(
    TestFaceDetection, LoadsThreeChannelImage
)
{
    auto const image = createImage();

    EXPECT_NO_THROW(detector_->loadImageToInput(image, 0));
}

TEST_F(
    TestFaceDetection, LoadsFourChannelImage
)
{
    auto const image = createImage(640, 480, CV_8UC4);

    EXPECT_NO_THROW(detector_->loadImageToInput(image, 0));
}

TEST_F(
    TestFaceDetection, StoresOriginalImage
)
{
    auto const image = createImage();

    detector_->loadImageToInput(image, 0);

    auto const original = detector_->getOriginalImage();

    EXPECT_FALSE(original.empty());
    EXPECT_EQ(original.size(), image.size());
    EXPECT_EQ(original.type(), image.type());
}

TEST_F(
    TestFaceDetection, StoresOriginalImagePixels
)
{
    auto const image = createImage();

    detector_->loadImageToInput(image, 0);

    auto const original = detector_->getOriginalImage();

    ASSERT_FALSE(original.empty());

    EXPECT_EQ(original.at<cv::Vec3b>(0, 0), image.at<cv::Vec3b>(0, 0));
}

TEST_F(
    TestFaceDetection, ThrowsWhenLoadingEmptyImage
)
{
    cv::Mat const image;

    EXPECT_THROW(detector_->loadImageToInput(image, 0), std::invalid_argument);
}

TEST_F(
    TestFaceDetection, ThrowsWhenLoadingUnsupportedImageType
)
{
    cv::Mat const image(480, 640, CV_8UC1);

    EXPECT_THROW(detector_->loadImageToInput(image, 0), std::invalid_argument);
}

TEST_F(
    TestFaceDetection, ReturnsFaceRegressor
)
{
    auto const regressor = detector_->getFaceRegressor();

    EXPECT_FALSE(regressor.empty());
}

TEST_F(
    TestFaceDetection, ReturnsFaceClassificator
)
{
    auto const classificator = detector_->getFaceClassificator();

    EXPECT_FALSE(classificator.empty());
}

TEST_F(
    TestFaceDetection, ReturnsEmptyRoiBeforeInference
)
{
    auto const roi = detector_->getFaceRoi();

    EXPECT_TRUE(roi.empty());
}

TEST_F(
    TestFaceDetection, ReturnsEmptyRoiAfterLoadingImage
)
{
    auto const image = createImage();

    detector_->loadImageToInput(image, 0);

    auto const roi = detector_->getFaceRoi();

    EXPECT_TRUE(roi.empty());
}

TEST_F(
    TestFaceDetection, RunsInferenceAfterLoadingImage
)
{
    auto const image = createImage();

    detector_->loadImageToInput(image, 0);

    EXPECT_NO_THROW(detector_->runInference());
}

TEST_F(
    TestFaceDetection, ReturnsOriginalImageAfterInference
)
{
    auto const image = createImage();

    detector_->loadImageToInput(image, 0);
    detector_->runInference();

    auto const original = detector_->getOriginalImage();

    EXPECT_FALSE(original.empty());
    EXPECT_EQ(original.size(), image.size());
}

TEST_F(
    TestFaceDetection, ReturnsFaceRoiAfterInference
)
{
    auto const image = createImage();

    detector_->loadImageToInput(image, 0);
    detector_->runInference();

    auto const roi = detector_->getFaceRoi();

    EXPECT_GE(roi.width, 0);
    EXPECT_GE(roi.height, 0);
}

TEST_F(
    TestFaceDetection, ThrowsWhenRunningInferenceWithoutImage
)
{
    EXPECT_THROW(detector_->runInference(), std::runtime_error);
}

TEST_F(
    TestFaceDetection, FindsAnUprightSquareRegionAroundTheFace
)
{
    auto const image =
        cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png", cv::IMREAD_COLOR);
    ASSERT_FALSE(image.empty());

    detector_->loadImageToInput(image, 0);
    detector_->runInference();

    auto const region = detector_->getFaceRegion();
    ASSERT_FALSE(region.empty());
    EXPECT_NEAR(region.center.x, 225.0F, 20.0F);
    EXPECT_NEAR(region.center.y, 125.0F, 25.0F);
    EXPECT_GT(region.size, 100.0F);
    EXPECT_LT(region.size, 260.0F);
    EXPECT_NEAR(region.angle, 0.0F, 0.15F);
    EXPECT_EQ(detector_->getFaceRoi(), region.boundingRect());
}

TEST_F(
    TestFaceDetection, RotatesTheRegionWithTheFace
)
{
    auto const image =
        cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png", cv::IMREAD_COLOR);
    ASSERT_FALSE(image.empty());
    cv::Mat rotated;
    cv::warpAffine(
        image,
        rotated,
        cv::getRotationMatrix2D({256.0F, 256.0F}, 30.0, 1.0),
        image.size(),
        cv::INTER_LINEAR,
        cv::BORDER_REPLICATE
    );

    detector_->loadImageToInput(rotated, 0);
    detector_->runInference();

    auto const region = detector_->getFaceRegion();
    ASSERT_FALSE(region.empty());
    EXPECT_LT(region.angle, -0.15F);
    EXPECT_GT(region.angle, -0.7F);
}

TEST(
    FaceRegionTest, MapsTheRegionOntoTheCrop
)
{
    my::FaceRegion const region{.center = {100.0F, 50.0F}, .size = 40.0F, .angle = 0.5F};
    auto const transform = region.imageToCrop({20, 20});
    ASSERT_FALSE(transform.empty());

    std::vector<cv::Point2f> mapped;
    cv::Point2f const along(std::cos(region.angle), std::sin(region.angle));
    cv::transform(
        std::vector<cv::Point2f>{region.center, region.center + (along * 20.0F)}, mapped, transform
    );
    EXPECT_NEAR(mapped.at(0).x, 10.0F, 1.0e-4F);
    EXPECT_NEAR(mapped.at(0).y, 10.0F, 1.0e-4F);
    EXPECT_NEAR(mapped.at(1).x, 20.0F, 1.0e-4F);
    EXPECT_NEAR(mapped.at(1).y, 10.0F, 1.0e-4F);

    auto const bounds = region.boundingRect();
    EXPECT_GT(bounds.width, 40);
    EXPECT_TRUE(bounds.contains({100, 50}));
}

TEST(
    FaceRegionTest, RejectsDegenerateRegions
)
{
    float const nan = std::numeric_limits<float>::quiet_NaN();
    for (my::FaceRegion const region : {
             my::FaceRegion{},
             my::FaceRegion{.center = {1.0F, 1.0F}, .size = 0.5F},
             my::FaceRegion{.center = {nan, 1.0F}, .size = 10.0F},
             my::FaceRegion{.center = {1.0F, 1.0F}, .size = 10.0F, .angle = nan},
         })
    {
        EXPECT_TRUE(region.empty());
        EXPECT_TRUE(region.boundingRect().empty());
        EXPECT_TRUE(region.imageToCrop({10, 10}).empty());
    }
    EXPECT_TRUE(
        (my::FaceRegion{.center = {1.0F, 1.0F}, .size = 10.0F}.imageToCrop({0, 10}).empty())
    );
}

TEST(
    FaceDetectionInjectionTest, RejectsNonFiniteDetectionCoordinates
)
{
    TestableFaceDetection detector(
        my::Detection(0.9F, 0, cv::Rect2f(std::numeric_limits<float>::quiet_NaN(), 0, 1, 1))
    );
    detector.loadImageToInput(cv::Mat(480, 640, CV_8UC3, cv::Scalar::all(128)), 0);

    ASSERT_NO_THROW(detector.runInference());
    EXPECT_TRUE(detector.getFaceRoi().empty());
}

TEST(
    FaceDetectionInjectionTest, RejectsDetectionWithInsufficientDimensions
)
{
    TestableFaceDetection detector(my::Detection(0.9F, 0, cv::Rect2f(0, 0, 0, 1)));
    detector.loadImageToInput(cv::Mat(480, 640, CV_8UC3, cv::Scalar::all(128)), 0);

    ASSERT_NO_THROW(detector.runInference());
    EXPECT_TRUE(detector.getFaceRoi().empty());
}

TEST(
    FaceDetectionInjectionTest, MapsLetterboxedDetectionsAndTurnsThemByTheEyes
)
{
    my::Detection detection(0.9F, 0, cv::Rect2f(0.4F, 0.4F, 0.2F, 0.2F));
    detection.keypoints.at(0) = {0.45F, 0.45F};
    detection.keypoints.at(1) = {0.55F, 0.55F};
    TestableFaceDetection detector(detection);
    detector.loadImageToInput(cv::Mat(480, 640, CV_8UC3, cv::Scalar::all(128)), 0);
    detector.runInference();

    auto const region = detector.getFaceRegion();
    EXPECT_NEAR(region.center.x, 320.0F, 1.0e-3F);
    EXPECT_NEAR(region.center.y, 240.0F, 1.0e-3F);
    EXPECT_NEAR(region.size, 0.2F * 640.0F * 1.5F, 1.0e-2F);
    EXPECT_NEAR(region.angle, std::numbers::pi_v<float> / 4.0F, 1.0e-4F);
}
