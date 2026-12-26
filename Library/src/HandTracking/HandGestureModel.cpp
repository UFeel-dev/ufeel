#include "HandTracking/HandGestureModel.hpp"

#include "HandTracking/HandLandmarkModel.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <string>

namespace
{

constexpr float DEPTH_NORMALIZATION = 0.4F;
constexpr float SCALE_EPSILON = 1e-5F;

void normalizeObject(
    std::array<cv::Point3f, HAND_LANDMARK_COUNT>& points,
    std::array<float, HAND_LANDMARK_COUNT * 3>& output
)
{
    auto const origin = points.front();
    float minimumX = std::numeric_limits<float>::max();
    float maximumX = std::numeric_limits<float>::lowest();
    float minimumY = std::numeric_limits<float>::max();
    float maximumY = std::numeric_limits<float>::lowest();
    for (auto& point : points)
    {
        point -= origin;
        minimumX = std::min(minimumX, point.x);
        maximumX = std::max(maximumX, point.x);
        minimumY = std::min(minimumY, point.y);
        maximumY = std::max(maximumY, point.y);
    }
    float const scale = std::max(maximumX - minimumX, maximumY - minimumY) + SCALE_EPSILON;
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        output.at(index * 3) = points.at(index).x / scale;
        output.at((index * 3) + 1) = points.at(index).y / scale;
        output.at((index * 3) + 2) = points.at(index).z / scale;
    }
}

} // namespace

auto ufeel::internal::gestureFeatures(
    const HandObservation& hand, cv::Size frameSize
) -> HandGestureFeatures
{
    HandGestureFeatures features;
    if (frameSize.width <= 0 || frameSize.height <= 0)
    {
        return features;
    }

    auto const width = static_cast<float>(frameSize.width);
    auto const height = static_cast<float>(frameSize.height);
    float const longest = std::max(width, height);
    std::array<cv::Point3f, HAND_LANDMARK_COUNT> points{};
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        auto const& point = hand.image.at(index);
        points.at(index) = {
            (((point.x / width) - 0.5F) * width / longest) + 0.5F,
            (((point.y / height) - 0.5F) * height / longest) + 0.5F,
            point.z / (DEPTH_NORMALIZATION * width),
        };
    }
    normalizeObject(points, features.landmarks);

    features.handedness = 1.0F - hand.rightHandScore;

    auto world = hand.world;
    normalizeObject(world, features.worldLandmarks);
    return features;
}

ufeel::internal::HandGestureModel::HandGestureModel(
    const std::string& modelDirectory
)
    : embedder_(modelDirectory + "/gesture_embedder.tflite")
    , classifier_(modelDirectory + "/canned_gesture_classifier.tflite")
{
    HandGestureFeatures const features;
    if (embedder_.getNumberOfInputs() != 3 ||
        embedder_.getInputSize(0) != sizeof(features.landmarks) ||
        embedder_.getInputSize(1) != sizeof(features.handedness) ||
        embedder_.getInputSize(2) != sizeof(features.worldLandmarks) ||
        classifier_.getInputSize(0) != embedder_.getOutputSize(0) ||
        classifier_.getOutputSize(0) != sizeof(HandGestureScores))
    {
        throw std::runtime_error("Unexpected hand gesture model tensors.");
    }
}

auto ufeel::internal::HandGestureModel::classify(
    const HandGestureFeatures& features
) -> HandGestureScores
{
    embedder_.loadBytesToInput(features.landmarks.data(), 0);
    embedder_.loadBytesToInput(&features.handedness, 1);
    embedder_.loadBytesToInput(features.worldLandmarks.data(), 2);
    embedder_.runInference();

    classifier_.loadBytesToInput(embedder_.getOutputData(0), 0);
    classifier_.runInference();

    HandGestureScores scores{};
    std::copy_n(classifier_.getOutputData(0), scores.size(), scores.begin());
    return scores;
}
