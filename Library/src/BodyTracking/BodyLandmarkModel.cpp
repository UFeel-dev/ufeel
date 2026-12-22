#include "BodyTracking/BodyLandmarkModel.hpp"

#include "BodyTracking/BodyRegion.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Inference/Detection.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>

namespace
{

constexpr int INPUT_SIZE = 256;
constexpr int INFERENCE_THREADS = 2;
constexpr int HEATMAP_SIZE = 64;
constexpr int HEATMAP_REACH = 3;
constexpr float HEATMAP_CONFIDENCE = 0.5F;

// ! the model adds 6 helper points to the 33 landmarks, the first two frame the next crop
constexpr std::size_t POINT_COUNT = 39;
constexpr std::size_t HIPS_POINT = 33;
constexpr std::size_t HEAD_POINT = 34;
constexpr std::size_t VALUES_PER_POINT = 5;

constexpr int LANDMARKS_OUTPUT = 0;
constexpr int PRESENCE_OUTPUT = 1;
constexpr int HEATMAP_OUTPUT = 3;
constexpr int WORLD_LANDMARKS_OUTPUT = 4;
constexpr std::size_t HEATMAP_VALUES =
    std::size_t{HEATMAP_SIZE} * std::size_t{HEATMAP_SIZE} * POINT_COUNT;

} // namespace

auto ufeel::internal::refineWithHeatmap(
    cv::Point2f point, std::span<const float> heatmap, int landmark
) -> cv::Point2f
{
    if (!cv::Rect2f(0.0F, 0.0F, 1.0F, 1.0F).contains(point))
    {
        return point;
    }
    int const column = static_cast<int>(point.x * HEATMAP_SIZE);
    int const row = static_cast<int>(point.y * HEATMAP_SIZE);

    auto const* const values = heatmap.data();
    float total = 0.0F;
    float best = 0.0F;
    cv::Point2f sum;
    for (int y = std::max(0, row - HEATMAP_REACH);
         y <= std::min(HEATMAP_SIZE - 1, row + HEATMAP_REACH);
         ++y)
    {
        for (int x = std::max(0, column - HEATMAP_REACH);
             x <= std::min(HEATMAP_SIZE - 1, column + HEATMAP_REACH);
             ++x)
        {
            auto const cell = (static_cast<std::size_t>((y * HEATMAP_SIZE) + x) * POINT_COUNT) +
                              static_cast<std::size_t>(landmark);
            float const confidence = sigmoid(values[cell]);
            total += confidence;
            best = std::max(best, confidence);
            sum += cv::Point2f(static_cast<float>(x), static_cast<float>(y)) * confidence;
        }
    }
    return best >= HEATMAP_CONFIDENCE ? sum / (total * static_cast<float>(HEATMAP_SIZE)) : point;
}

ufeel::internal::BodyLandmarkModel::BodyLandmarkModel(
    const std::string& modelDirectory
)
    : model_(modelDirectory + "/pose_landmarks_full.tflite", INFERENCE_THREADS)
{
    model_.setImageInputRange(0.0F, 1.0F);
    if (model_.getNumberOfOutputs() != 5 ||
        model_.getOutputSize(LANDMARKS_OUTPUT) != POINT_COUNT * VALUES_PER_POINT * sizeof(float) ||
        model_.getOutputSize(PRESENCE_OUTPUT) != sizeof(float) ||
        model_.getOutputSize(HEATMAP_OUTPUT) != HEATMAP_VALUES * sizeof(float) ||
        model_.getOutputSize(WORLD_LANDMARKS_OUTPUT) != POINT_COUNT * 3 * sizeof(float))
    {
        throw std::runtime_error("Unexpected body landmark model outputs.");
    }
}

auto ufeel::internal::BodyLandmarkModel::run(
    const cv::Mat& frame, const CropRegion& region
) -> std::optional<BodyObservation>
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
    std::span<const float> const heatmap(model_.getOutputData(HEATMAP_OUTPUT), HEATMAP_VALUES);
    auto const framePoint = [&](std::size_t index) -> cv::Point3f {
        auto const at = index * VALUES_PER_POINT;
        auto const point = cv::Point3f(points[at], points[at + 1], points[at + 2]) /
                           static_cast<float>(INPUT_SIZE);
        auto const refined =
            refineWithHeatmap({point.x, point.y}, heatmap, static_cast<int>(index));
        return region.toFrame({refined.x, refined.y, point.z});
    };

    BodyObservation observation;
    observation.presence = *model_.getOutputData(PRESENCE_OUTPUT);
    for (std::size_t index = 0; index < BODY_LANDMARK_COUNT; ++index)
    {
        auto const at = index * 3;
        observation.image.at(index) = framePoint(index);
        observation.world.at(index) = region.rotate({world[at], world[at + 1], world[at + 2]});
        observation.visibility.at(index) = sigmoid(points[(index * VALUES_PER_POINT) + 3]);
        if (!isFinite(observation.image.at(index)) || !isFinite(observation.world.at(index)))
        {
            return std::nullopt;
        }
    }
    auto const hips = framePoint(HIPS_POINT);
    auto const head = framePoint(HEAD_POINT);
    if (!isFinite(hips) || !isFinite(head))
    {
        return std::nullopt;
    }
    observation.next = regionAround({hips.x, hips.y}, {head.x, head.y});
    return observation;
}
