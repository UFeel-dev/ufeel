#include "HandTracking/HandLandmarkModel.hpp"

#include "HandTracking/HandRegion.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"

#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

constexpr int INPUT_SIZE = 224;
constexpr int INFERENCE_THREADS = 2;
constexpr std::size_t POINT_VALUES = HAND_LANDMARK_COUNT * 3;

constexpr int LANDMARKS_OUTPUT = 0;
constexpr int PRESENCE_OUTPUT = 1;
constexpr int HANDEDNESS_OUTPUT = 2;
constexpr int WORLD_LANDMARKS_OUTPUT = 3;

} // namespace

ufeel::internal::HandLandmarkModel::HandLandmarkModel(
    const std::string& modelDirectory
)
    : model_(modelDirectory + "/hand_landmark_full.tflite", INFERENCE_THREADS)
{
    model_.setImageInputRange(0.0F, 1.0F);
    if (model_.getNumberOfOutputs() != 4 ||
        model_.getOutputSize(LANDMARKS_OUTPUT) != POINT_VALUES * sizeof(float) ||
        model_.getOutputSize(PRESENCE_OUTPUT) != sizeof(float) ||
        model_.getOutputSize(HANDEDNESS_OUTPUT) != sizeof(float) ||
        model_.getOutputSize(WORLD_LANDMARKS_OUTPUT) != POINT_VALUES * sizeof(float))
    {
        throw std::runtime_error("Unexpected hand landmark model outputs.");
    }
}

auto ufeel::internal::HandLandmarkModel::run(
    const cv::Mat& frame, const HandRegion& region
) -> std::optional<HandObservation>
{
    cv::Size const inputSize(INPUT_SIZE, INPUT_SIZE);
    auto const frameToCrop = region.imageToCrop(inputSize);
    if (frame.empty() || frameToCrop.empty())
    {
        return std::nullopt;
    }

    cv::Mat crop;
    cv::warpAffine(
        frame,
        crop,
        frameToCrop,
        inputSize,
        cv::INTER_LINEAR,
        cv::BORDER_CONSTANT,
        cv::Scalar::all(0)
    );
    model_.loadImageToInput(crop, 0);
    model_.runInference();

    auto const* points = model_.getOutputData(LANDMARKS_OUTPUT);
    auto const* world = model_.getOutputData(WORLD_LANDMARKS_OUTPUT);

    HandObservation observation;
    observation.presence = *model_.getOutputData(PRESENCE_OUTPUT);
    observation.rightHandScore = *model_.getOutputData(HANDEDNESS_OUTPUT);

    cv::Mat cropToFrame;
    cv::invertAffineTransform(frameToCrop, cropToFrame);
    std::vector<cv::Point2f> cropPoints;
    cropPoints.reserve(observation.image.size());
    for (std::size_t index = 0; index < observation.image.size(); ++index)
    {
        cropPoints.emplace_back(points[index * 3], points[(index * 3) + 1]);
    }
    std::vector<cv::Point2f> framePoints;
    cv::transform(cropPoints, framePoints, cropToFrame);

    float const depthScale = region.size / static_cast<float>(INPUT_SIZE);
    float const cosine = std::cos(region.angle);
    float const sine = std::sin(region.angle);
    for (std::size_t index = 0; index < observation.image.size(); ++index)
    {
        auto const& point = framePoints.at(index);
        float const depth = points[(index * 3) + 2] * depthScale;
        float const worldX = world[index * 3];
        float const worldY = world[(index * 3) + 1];
        float const worldZ = world[(index * 3) + 2];
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(depth) ||
            !std::isfinite(worldX) || !std::isfinite(worldY) || !std::isfinite(worldZ))
        {
            return std::nullopt;
        }
        observation.image.at(index) = {point.x, point.y, depth};
        observation.world.at(index) = {
            (cosine * worldX) - (sine * worldY), (sine * worldX) + (cosine * worldY), worldZ};
    }
    return observation;
}
