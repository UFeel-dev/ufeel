#include "HandTracking/PalmDetectionModel.hpp"

#include "HandTracking/HandRegion.hpp"
#include "Inference/Detection.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

constexpr int INPUT_SIZE = 192;
constexpr int INFERENCE_THREADS = 2;
constexpr std::size_t VALUES_PER_ANCHOR = 18;

// ! mediapipe lists 4 ssd layers (strides 8, 16, 16, 16), the three stride-16 layers share one grid
constexpr std::array<ufeel::internal::AnchorLayer, 2> ANCHOR_LAYERS = {{
    {.stride = 8, .anchorsPerCell = 2},
    {.stride = 16, .anchorsPerCell = 6},
}};

} // namespace

auto ufeel::internal::palmAnchors() -> std::vector<cv::Point2f>
{
    return anchorCenters(INPUT_SIZE, ANCHOR_LAYERS);
}

ufeel::internal::PalmDetectionModel::PalmDetectionModel(
    const std::string& modelDirectory
)
    : model_(modelDirectory + "/palm_detection_full.tflite", INFERENCE_THREADS)
    , anchors_(palmAnchors())
{
    model_.setImageInputRange(0.0F, 1.0F);
    if (model_.getOutputSize(0) != anchors_.size() * VALUES_PER_ANCHOR * sizeof(float) ||
        model_.getOutputSize(1) != anchors_.size() * sizeof(float))
    {
        throw std::runtime_error("Unexpected palm detection model outputs.");
    }
}

auto ufeel::internal::PalmDetectionModel::detect(
    const cv::Mat& frame
) -> std::vector<PalmDetection>
{
    if (frame.empty())
    {
        return {};
    }

    auto const letterbox = Letterbox::of(frame.size(), INPUT_SIZE);
    model_.loadImageToInput(letterbox.apply(frame), 0);
    model_.runInference();

    std::span<const float> const regressors(
        model_.getOutputData(0), anchors_.size() * VALUES_PER_ANCHOR
    );
    std::span<const float> const scores(model_.getOutputData(1), anchors_.size());
    return decodeDetections<PALM_KEYPOINT_COUNT>(regressors, scores, anchors_, letterbox);
}
