#include "EyeTracking/IrisDetection/FaceDetection.hpp"

#include "EyeTracking/IrisDetection/DetectionPostProcess.hpp"
#include "EyeTracking/IrisDetection/ModelLoader.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <opencv2/core/base.hpp>
#include <opencv2/core/hal/interface.h>
#include <opencv2/core/mat.hpp>
#include <opencv2/core/types.hpp>
#include <opencv2/imgproc.hpp>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

constexpr float DETECTION_REGION_SCALE = 1.5F;
constexpr int RIGHT_EYE_KEYPOINT = 0;
constexpr int LEFT_EYE_KEYPOINT = 1;

[[nodiscard]] auto isFinite(
    cv::Point2f point
) -> bool
{
    return std::isfinite(point.x) && std::isfinite(point.y);
}

} // namespace

auto my::FaceRegion::empty() const -> bool
{
    return !(size >= 1.0F) || !isFinite(center) || !std::isfinite(angle);
}

auto my::FaceRegion::boundingRect() const -> cv::Rect
{
    if (empty())
    {
        return {};
    }
    return cv::RotatedRect(
               center, cv::Size2f(size, size), angle * 180.0F / std::numbers::pi_v<float>
    )
        .boundingRect();
}

auto my::FaceRegion::imageToCrop(
    cv::Size outputSize
) const -> cv::Mat
{
    if (empty() || outputSize.width <= 0 || outputSize.height <= 0)
    {
        return {};
    }
    double const cosine = std::cos(angle);
    double const sine = std::sin(angle);
    double const scaleX = outputSize.width / static_cast<double>(size);
    double const scaleY = outputSize.height / static_cast<double>(size);
    cv::Mat transform(2, 3, CV_64F);
    transform.at<double>(0, 0) = scaleX * cosine;
    transform.at<double>(0, 1) = scaleX * sine;
    transform.at<double>(1, 0) = -scaleY * sine;
    transform.at<double>(1, 1) = scaleY * cosine;
    transform.at<double>(0, 2) = (outputSize.width / 2.0) -
                                 (transform.at<double>(0, 0) * center.x) -
                                 (transform.at<double>(0, 1) * center.y);
    transform.at<double>(1, 2) = (outputSize.height / 2.0) -
                                 (transform.at<double>(1, 0) * center.x) -
                                 (transform.at<double>(1, 1) * center.y);
    return transform;
}

my::FaceDetection::FaceDetection(
    const std::string& modelDir
)
    : my::ModelLoader(modelDir + "/face_detection_short.tflite")
{
}

void my::FaceDetection::loadImageToInput(
    const cv::Mat& inputImage, int /*idx*/
)
{
    if (inputImage.empty())
    {
        throw std::invalid_argument("Cannot load an empty image.");
    }
    if (inputImage.type() != CV_8UC3 && inputImage.type() != CV_8UC4)
    {
        throw std::invalid_argument("Image must have type CV_8UC3 or CV_8UC4.");
    }
    region_ = {};
    originImage_ = inputImage;
}

void my::FaceDetection::runInference()
{
    region_ = {};
    if (originImage_.empty())
    {
        throw std::runtime_error("No image was loaded for face detection.");
    }

    auto const shape = getInputShape(0);
    if (shape.size() < 3 || shape.at(1) <= 0 || shape.at(2) <= 0)
    {
        throw std::runtime_error("Unsupported face detection input shape.");
    }
    inputSize_ = cv::Size2f(static_cast<float>(shape.at(2)), static_cast<float>(shape.at(1)));
    letterboxScale_ = std::min(
        inputSize_.width / static_cast<float>(originImage_.cols),
        inputSize_.height / static_cast<float>(originImage_.rows)
    );
    letterboxPadding_ = {
        (inputSize_.width - (static_cast<float>(originImage_.cols) * letterboxScale_)) * 0.5F,
        (inputSize_.height - (static_cast<float>(originImage_.rows) * letterboxScale_)) * 0.5F,
    };
    cv::Mat const imageToInput =
        (cv::Mat_<double>(2, 3) << letterboxScale_,
         0.0,
         letterboxPadding_.x,
         0.0,
         letterboxScale_,
         letterboxPadding_.y);
    cv::Mat letterboxed;
    cv::warpAffine(
        originImage_,
        letterboxed,
        imageToInput,
        cv::Size(shape.at(2), shape.at(1)),
        cv::INTER_LINEAR,
        cv::BORDER_CONSTANT,
        cv::Scalar::all(0)
    );
    ModelLoader::loadImageToInput(letterboxed, 0);
    ModelLoader::runInference();

    auto const regressor = getFaceRegressor();
    auto const classificator = getFaceClassificator();
    auto const detection = detectFace(regressor, classificator);

    if (detection.classId != -1)
    {
        region_ = calculateRegionFromDetection(detection);
    }
}

auto my::FaceDetection::detectFace(
    const std::vector<float>& regressor, const std::vector<float>& classificator
) const -> Detection
{
    return postProcessor_.getHighestScoreDetection(regressor, classificator);
}

auto my::FaceDetection::getOriginalImage() const -> cv::Mat
{
    return originImage_;
}

auto my::FaceDetection::getFaceRegressor() const -> std::vector<float>
{
    return ModelLoader::loadOutput(0);
}

auto my::FaceDetection::getFaceClassificator() const -> std::vector<float>
{
    return ModelLoader::loadOutput(1);
}

auto my::FaceDetection::getFaceRoi() const -> cv::Rect
{
    return region_.boundingRect();
}

auto my::FaceDetection::getFaceRegion() const -> FaceRegion
{
    return region_;
}

auto my::FaceDetection::calculateRegionFromDetection(
    const Detection& detection
) const -> FaceRegion
{
    if (originImage_.empty() || letterboxScale_ <= 0.0F)
    {
        return {};
    }

    auto const toImage = [this](cv::Point2f normalized) -> cv::Point2f {
        return {
            ((normalized.x * inputSize_.width) - letterboxPadding_.x) / letterboxScale_,
            ((normalized.y * inputSize_.height) - letterboxPadding_.y) / letterboxScale_,
        };
    };

    auto const center = toImage((detection.roi.tl() + detection.roi.br()) * 0.5F);
    float const width = detection.roi.width * inputSize_.width / letterboxScale_;
    float const height = detection.roi.height * inputSize_.height / letterboxScale_;
    if (!isFinite(center) || !std::isfinite(width) || !std::isfinite(height) || width < 1.0F ||
        height < 1.0F)
    {
        return {};
    }

    auto const rightEye = toImage(detection.keypoints.at(RIGHT_EYE_KEYPOINT));
    auto const leftEye = toImage(detection.keypoints.at(LEFT_EYE_KEYPOINT));
    auto const eyes = leftEye - rightEye;
    float const angle = isFinite(eyes) && cv::norm(eyes) >= 1.0 ? std::atan2(eyes.y, eyes.x) : 0.0F;

    return {
        .center = center,
        .size = std::max(width, height) * DETECTION_REGION_SCALE,
        .angle = angle,
    };
}
