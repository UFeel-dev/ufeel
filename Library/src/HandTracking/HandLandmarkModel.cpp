#include "HandTracking/HandLandmarkModel.hpp"

#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>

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
    const cv::Mat& frame, const CropRegion& region
) -> std::optional<HandObservation>
{
    auto const crop = region.crop(frame, INPUT_SIZE);
    if (crop.empty())
    {
        return std::nullopt;
    }
    model_.loadImageToInput(crop, 0);
    model_.runInference();

    auto const* points = model_.getOutputData(LANDMARKS_OUTPUT);
    auto const* world = model_.getOutputData(WORLD_LANDMARKS_OUTPUT);

    HandObservation observation;
    observation.presence = *model_.getOutputData(PRESENCE_OUTPUT);
    observation.rightHandScore = *model_.getOutputData(HANDEDNESS_OUTPUT);
    for (std::size_t index = 0; index < HAND_LANDMARK_COUNT; ++index)
    {
        auto const at = index * 3;
        observation.image.at(index) = region.toFrame(
            cv::Point3f(points[at], points[at + 1], points[at + 2]) / static_cast<float>(INPUT_SIZE)
        );
        observation.world.at(index) = region.rotate({world[at], world[at + 1], world[at + 2]});
        if (!isFinite(observation.image.at(index)) || !isFinite(observation.world.at(index)))
        {
            return std::nullopt;
        }
    }
    return observation;
}
