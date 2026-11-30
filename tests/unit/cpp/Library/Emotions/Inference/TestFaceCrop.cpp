#include "Emotions/Inference/FaceCrop.hpp"
#include "Emotions/Inference/FaceDetector.hpp"
#include "Library/Emotions/Inference/StubFaceDetectorYN.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/cvstd_wrapper.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"

#include <gtest/gtest.h>

namespace
{

auto detection(
    const cv::Rect2f& box,
    const cv::Point2f& leftEye = {0.0F, 0.0F},
    const cv::Point2f& rightEye = {1.0F, 0.0F}
) -> FaceDetection
{
    return {.box = box, .leftEye = leftEye, .rightEye = rightEye};
}

auto meanRowOfDarkPixels(
    const cv::Mat& crop, int firstColumn, int lastColumn
) -> double
{
    double sum = 0.0;
    int count = 0;
    for (int row = 0; row < crop.rows; ++row)
    {
        for (int column = firstColumn; column < lastColumn; ++column)
        {
            if (crop.at<cv::Vec3b>(row, column)(0) < 50)
            {
                sum += row;
                ++count;
            }
        }
    }
    return count > 0 ? sum / count : -1.0;
}

} // namespace

TEST(
    FaceCropTest, ReturnsNothingWhenNoFaceIsDetected
)
{
    FaceCrop crop(FaceDetector::fromDetector(cv::makePtr<StubFaceDetectorYN>(cv::Mat{})), 64);
    const cv::Mat image(80, 120, CV_8UC3, cv::Scalar(10, 20, 30));

    EXPECT_FALSE(crop(image).has_value());
}

TEST(
    FaceCropTest, CropsTheDetectedFaceToASquareModelInput
)
{
    cv::Mat faces = cv::Mat::zeros(1, 15, CV_32F);
    faces.at<float>(0, 0) = 20.0F;
    faces.at<float>(0, 1) = 30.0F;
    faces.at<float>(0, 2) = 40.0F;
    faces.at<float>(0, 3) = 20.0F;
    FaceCrop crop(FaceDetector::fromDetector(cv::makePtr<StubFaceDetectorYN>(faces)), 64);
    const cv::Mat image(100, 100, CV_8UC3, cv::Scalar(10, 20, 30));

    const auto cropped = crop(image);
    if (!cropped)
    {
        FAIL() << "the detected face was not cropped";
    }

    EXPECT_EQ(cropped->size(), cv::Size(64, 64));
}

TEST(
    FaceCropTest, ScaleControlsHowMuchContextSurroundsTheFace
)
{
    cv::Mat image(200, 200, CV_8UC3, cv::Scalar::all(0));
    cv::rectangle(image, cv::Rect(80, 80, 40, 40), cv::Scalar::all(255), cv::FILLED);
    const auto face = detection(cv::Rect2f(80.0F, 80.0F, 40.0F, 40.0F));

    const auto tight = cropFace(image, face, 32, {.scale = 1.0F, .alignEyes = false});
    const auto wide = cropFace(image, face, 32, {.scale = 2.0F, .alignEyes = false});
    if (!tight || !wide)
    {
        FAIL() << "the face was not cropped";
    }

    EXPECT_EQ(tight->at<cv::Vec3b>(1, 1), cv::Vec3b(255, 255, 255));
    EXPECT_EQ(wide->at<cv::Vec3b>(1, 1), cv::Vec3b(0, 0, 0));
    EXPECT_EQ(wide->at<cv::Vec3b>(16, 16), cv::Vec3b(255, 255, 255));
}

TEST(
    FaceCropTest, ReplicatesImageBordersInsteadOfPaddingWithBlack
)
{
    const cv::Mat image(50, 50, CV_8UC3, cv::Scalar(10, 20, 30));
    const auto face = detection(cv::Rect2f(-10.0F, -10.0F, 40.0F, 40.0F));

    const auto cropped = cropFace(image, face, 64, {.scale = 2.0F});
    if (!cropped)
    {
        FAIL() << "the face was not cropped";
    }

    cv::Mat difference;
    cv::absdiff(*cropped, cv::Scalar(10, 20, 30), difference);
    EXPECT_EQ(cv::countNonZero(difference.reshape(1)), 0);
}

TEST(
    FaceCropTest, AlignsTheEyesHorizontally
)
{
    cv::Mat image(200, 200, CV_8UC3, cv::Scalar::all(200));
    const cv::Point2f leftEye(70.0F, 90.0F);
    const cv::Point2f rightEye(130.0F, 110.0F);
    cv::circle(image, leftEye, 6, cv::Scalar::all(0), cv::FILLED);
    cv::circle(image, rightEye, 6, cv::Scalar::all(0), cv::FILLED);
    const auto face = detection(cv::Rect2f(60.0F, 60.0F, 80.0F, 90.0F), leftEye, rightEye);

    const auto aligned = cropFace(image, face, 100, {.scale = 1.2F});
    if (!aligned)
    {
        FAIL() << "the face was not cropped";
    }

    const double leftRow = meanRowOfDarkPixels(*aligned, 0, 50);
    const double rightRow = meanRowOfDarkPixels(*aligned, 50, 100);
    ASSERT_GE(leftRow, 0.0);
    ASSERT_GE(rightRow, 0.0);
    EXPECT_NEAR(leftRow, rightRow, 1.5);
}

TEST(
    FaceCropTest, RejectsEmptyAndOutOfImageBoxes
)
{
    const cv::Mat image(100, 100, CV_8UC3, cv::Scalar(70, 80, 90));

    EXPECT_FALSE(cropFace(image, detection(cv::Rect2f(20.0F, 30.0F, 10.0F, 0.0F)), 64, {}));
    EXPECT_FALSE(cropFace(image, detection(cv::Rect2f(120.0F, 120.0F, 10.0F, 10.0F)), 64, {}));
}
