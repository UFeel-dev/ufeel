#include "Emotions/Inference/FaceCrop.hpp"

#include "Emotions/Inference/FaceDetector.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/cvdef.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

auto cropFace(
    const cv::Mat& image, const FaceDetection& face, int size, const FaceCropSettings& settings
) -> std::optional<cv::Mat>
{
    const auto& box = face.box;
    const cv::Rect2f bounds(
        0.0F, 0.0F, static_cast<float>(image.cols), static_cast<float>(image.rows)
    );
    if (box.width <= 0.0F || box.height <= 0.0F || (box & bounds).area() <= 0.0F)
    {
        return std::nullopt;
    }

    const double extent = std::max(box.width, box.height);
    const int side = std::max(1, static_cast<int>(std::lround(extent * settings.scale)));
    const double centerX = box.x + (box.width / 2.0);
    const double centerY = box.y + (box.height / 2.0) + (settings.shiftY * extent);

    double angle = 0.0;
    if (settings.alignEyes)
    {
        const cv::Point2f eyes = face.rightEye - face.leftEye;
        angle = std::atan2(eyes.y, eyes.x) * 180.0 / CV_PI;
    }

    cv::Mat matrix = cv::getRotationMatrix2D(
        cv::Point2f(static_cast<float>(centerX), static_cast<float>(centerY)), angle, 1.0
    );
    matrix.at<double>(0, 2) += (side / 2.0) - centerX;
    matrix.at<double>(1, 2) += (side / 2.0) - centerY;

    cv::Mat patch;
    cv::warpAffine(
        image, patch, matrix, cv::Size(side, side), cv::INTER_LINEAR, cv::BORDER_REPLICATE
    );

    cv::Mat crop;
    cv::resize(
        patch, crop, cv::Size(size, size), 0.0, 0.0, side > size ? cv::INTER_AREA : cv::INTER_LINEAR
    );
    return crop;
}

FaceCrop::FaceCrop(
    FaceDetector detector, int size, FaceCropSettings settings
)
    : detector_(std::move(detector))
    , size_(size)
    , settings_(settings)
{
}

auto FaceCrop::operator()(
    const cv::Mat& image
) -> std::optional<cv::Mat>
{
    auto face = crop(image);
    if (!face)
    {
        return std::nullopt;
    }
    return std::move(face->image);
}

auto FaceCrop::crop(
    const cv::Mat& image
) -> std::optional<CroppedFace>
{
    const auto detection = detector_.detect(image, followed_);
    if (!detection)
    {
        return std::nullopt;
    }
    if (followed_)
    {
        const auto width = static_cast<float>(image.cols);
        const auto height = static_cast<float>(image.rows);
        followed_ = cv::Rect2f(
            detection->box.x / width,
            detection->box.y / height,
            detection->box.width / width,
            detection->box.height / height
        );
    }
    auto face = cropFace(image, *detection, size_, settings_);
    if (!face)
    {
        return std::nullopt;
    }
    return CroppedFace{.image = std::move(*face), .box = detection->box};
}

void FaceCrop::follow(
    const std::optional<cv::Rect2f>& face
)
{
    followed_ = face;
}
