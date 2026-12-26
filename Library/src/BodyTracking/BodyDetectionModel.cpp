#include "BodyTracking/BodyDetectionModel.hpp"

#include "BodyTracking/BodyRegion.hpp"
#include "Inference/Detection.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

constexpr int INPUT_SIZE = 224;
constexpr int INFERENCE_THREADS = 2;
constexpr std::size_t VALUES_PER_ANCHOR = 12;

constexpr std::array<ufeel::internal::AnchorLayer, 3> ANCHOR_LAYERS = {{
    {.stride = 8, .anchorsPerCell = 2},
    {.stride = 16, .anchorsPerCell = 2},
    {.stride = 32, .anchorsPerCell = 6},
}};

} // namespace

ufeel::internal::BodyDetectionModel::BodyDetectionModel(
    const std::string& modelDirectory
)
    : model_(modelDirectory + "/pose_detector.tflite", INFERENCE_THREADS)
    , anchors_(anchorCenters(INPUT_SIZE, ANCHOR_LAYERS))
{
    if (model_.getOutputSize(0) != anchors_.size() * VALUES_PER_ANCHOR * sizeof(float) ||
        model_.getOutputSize(1) != anchors_.size() * sizeof(float))
    {
        throw std::runtime_error("Unexpected body detection model outputs.");
    }
}

auto ufeel::internal::BodyDetectionModel::detect(
    const cv::Mat& frame
) -> std::vector<BodyDetection>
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
    return decodeDetections<BODY_KEYPOINT_COUNT>(regressors, scores, anchors_, letterbox);
}
