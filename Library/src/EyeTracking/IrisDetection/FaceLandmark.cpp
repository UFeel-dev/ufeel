#include "EyeTracking/IrisDetection/FaceLandmark.hpp"

#include "EyeTracking/IrisDetection/FaceDetection.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr int FACE_LANDMARKS = 468;
constexpr int REGION_LEFT_LANDMARK = 33;
constexpr int REGION_RIGHT_LANDMARK = 263;
constexpr float LANDMARK_REGION_SCALE = 1.5F;
constexpr float MINIMUM_FACE_PRESENCE = 0.5F;

auto isFaceLandmarkIndexValid(
    int index
) -> bool
{
    return index >= 0 && index < FACE_LANDMARKS;
}

auto isSameFace(
    const my::FaceRegion& face, const my::FaceRegion& followed
) -> bool
{
    return followed.empty() || cv::norm(face.center - followed.center) < followed.size * 0.5;
}

auto inputSizeOf(
    const std::vector<int>& shape
) -> cv::Size
{
    if (shape.size() < 3 || shape.at(1) <= 0 || shape.at(2) <= 0)
    {
        return {};
    }
    return {shape.at(2), shape.at(1)};
}

} // namespace

my::FaceLandmark::FaceLandmark(
    const std::string& modelPath
)
    : FaceLandmark(modelPath, std::make_unique<ModelLoader>(modelPath + "/face_landmark.tflite"))
{
}

my::FaceLandmark::FaceLandmark(
    const std::string& modelPath, std::unique_ptr<my::ModelLoader> landmarkModel
)
    : FaceDetection(modelPath)
    , landmarkModel_(std::move(landmarkModel))
{
    landmarkModel_->setImageInputRange(0.0F, 1.0F);
}

void my::FaceLandmark::runInference()
{
    auto const followed = followedRegion();
    if (std::exchange(followedChanged_, false) && trackedRegion_ &&
        !isSameFace(*trackedRegion_, followed))
    {
        trackedRegion_.reset();
    }
    if (trackedRegion_ && runLandmarks(*trackedRegion_))
    {
        trackedRegion_ = regionFromLandmarks();
        return;
    }
    trackedRegion_.reset();
    landmarks_.clear();

    FaceDetection::runInference();
    auto const detected = getFaceRegion();
    bool const isSomebodyElse = !detected.empty() && !isSameFace(detected, followed);
    if (!(isSomebodyElse && runLandmarksTwice(followed)) && !runLandmarksTwice(detected))
    {
        landmarks_.clear();
        return;
    }
    trackedRegion_ = regionFromLandmarks();
}

void my::FaceLandmark::follow(
    const std::optional<cv::Rect2f>& face
)
{
    followed_ = face;
    followedChanged_ = face.has_value();
}

auto my::FaceLandmark::followedRegion() const -> FaceRegion
{
    if (!followed_)
    {
        return {};
    }

    auto const image = getOriginalImage();
    auto const width = static_cast<float>(image.cols);
    auto const height = static_cast<float>(image.rows);
    auto const center = (followed_->tl() + followed_->br()) * 0.5F;
    return {
        .center = {center.x * width, center.y * height},
        .size =
            std::max(followed_->width * width, followed_->height * height) * LANDMARK_REGION_SCALE,
    };
}

auto my::FaceLandmark::runLandmarksTwice(
    const FaceRegion& region
) -> bool
{
    return !region.empty() && runLandmarks(region) && runLandmarks(regionFromLandmarks());
}

auto my::FaceLandmark::runLandmarks(
    const FaceRegion& region
) -> bool
{
    landmarks_.clear();
    presence_ = 0.0F;

    auto const inputSize = inputSizeOf(landmarkModel_->getInputShape(0));
    auto const imageToCrop = region.imageToCrop(inputSize);
    auto const image = getOriginalImage();
    if (inputSize.empty() || imageToCrop.empty() || image.empty())
    {
        return false;
    }

    cv::Mat crop;
    cv::warpAffine(
        image,
        crop,
        imageToCrop,
        inputSize,
        cv::INTER_LINEAR,
        cv::BORDER_CONSTANT,
        cv::Scalar::all(0)
    );
    landmarkModel_->loadImageToInput(crop, 0);
    landmarkModel_->runInference();

    auto const* output = landmarkModel_->getOutputData(0);
    if (output == nullptr || landmarkModel_->getOutputSize(0) <
                                 static_cast<std::size_t>(FACE_LANDMARKS) * 3 * sizeof(float))
    {
        return false;
    }

    auto const* presence = landmarkModel_->getOutputData(1);
    if (presence != nullptr && landmarkModel_->getOutputSize(1) >= sizeof(float))
    {
        presence_ = 1.0F / (1.0F + std::exp(-*presence));
        if (!(presence_ >= MINIMUM_FACE_PRESENCE))
        {
            return false;
        }
    }
    else
    {
        presence_ = 1.0F;
    }

    cv::Mat cropToImage;
    cv::invertAffineTransform(imageToCrop, cropToImage);
    std::vector<cv::Point2f> cropPoints;
    cropPoints.reserve(FACE_LANDMARKS);
    for (int index = 0; index < FACE_LANDMARKS; ++index)
    {
        cropPoints.emplace_back(
            output[static_cast<std::ptrdiff_t>(index) * 3], output[(index * 3) + 1]
        );
    }
    std::vector<cv::Point2f> imagePoints;
    cv::transform(cropPoints, imagePoints, cropToImage);

    float const depthScale = region.size / static_cast<float>(inputSize.width);
    landmarks_.reserve(FACE_LANDMARKS);
    for (int index = 0; index < FACE_LANDMARKS; ++index)
    {
        auto const& point = imagePoints.at(static_cast<std::size_t>(index));
        float const depth = output[(index * 3) + 2] * depthScale;
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(depth))
        {
            landmarks_.clear();
            return false;
        }
        landmarks_.emplace_back(point.x, point.y, depth);
    }
    return true;
}

auto my::FaceLandmark::regionFromLandmarks() const -> FaceRegion
{
    if (landmarks_.size() != static_cast<std::size_t>(FACE_LANDMARKS))
    {
        return {};
    }

    auto const& left = landmarks_.at(REGION_LEFT_LANDMARK);
    auto const& right = landmarks_.at(REGION_RIGHT_LANDMARK);
    float const angle = std::atan2(right.y - left.y, right.x - left.x);
    float const cosine = std::cos(angle);
    float const sine = std::sin(angle);

    cv::Point2f minimum(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
    cv::Point2f maximum(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
    for (auto const& landmark : landmarks_)
    {
        cv::Point2f const aligned(
            (cosine * landmark.x) + (sine * landmark.y),
            (-sine * landmark.x) + (cosine * landmark.y)
        );
        minimum = {std::min(minimum.x, aligned.x), std::min(minimum.y, aligned.y)};
        maximum = {std::max(maximum.x, aligned.x), std::max(maximum.y, aligned.y)};
    }
    cv::Point2f const alignedCenter = (minimum + maximum) * 0.5F;
    return {
        .center =
            {(cosine * alignedCenter.x) - (sine * alignedCenter.y),
             (sine * alignedCenter.x) + (cosine * alignedCenter.y)},
        .size = std::max(maximum.x - minimum.x, maximum.y - minimum.y) * LANDMARK_REGION_SCALE,
        .angle = angle,
    };
}

auto my::FaceLandmark::getFaceRoi() const -> cv::Rect
{
    if (landmarks_.empty() || !trackedRegion_)
    {
        return {};
    }
    return trackedRegion_->boundingRect();
}

auto my::FaceLandmark::getFaceLandmarkAt(
    int index
) const -> cv::Point
{
    auto const landmark = getFaceLandmark3DAt(index);
    return {static_cast<int>(std::lround(landmark.x)), static_cast<int>(std::lround(landmark.y))};
}

auto my::FaceLandmark::getFaceLandmark3DAt(
    int index
) const -> cv::Point3f
{
    if (!isFaceLandmarkIndexValid(index) || landmarks_.empty())
    {
        return {};
    }
    return landmarks_.at(static_cast<std::size_t>(index));
}

auto my::FaceLandmark::getAllFaceLandmarks() const -> std::vector<cv::Point>
{
    if (landmarks_.empty())
    {
        return {};
    }

    std::vector<cv::Point> landmarks;
    landmarks.reserve(FACE_LANDMARKS);

    for (int index = 0; index < FACE_LANDMARKS; ++index)
    {
        landmarks.push_back(getFaceLandmarkAt(index));
    }

    return landmarks;
}

auto my::FaceLandmark::loadOutput(
    int /*index*/
) const -> std::vector<float>
{
    return landmarkModel_->loadOutput();
}

auto my::FaceLandmark::getFacePresence() const -> float
{
    return presence_;
}

void my::FaceLandmark::resetTracking()
{
    trackedRegion_.reset();
}
