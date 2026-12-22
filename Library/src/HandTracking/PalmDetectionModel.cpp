#include "HandTracking/PalmDetectionModel.hpp"

#include "HandTracking/HandRegion.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr int INPUT_SIZE = 192;
constexpr int INFERENCE_THREADS = 2;
constexpr std::size_t ANCHOR_COUNT = 2016;
constexpr std::size_t VALUES_PER_ANCHOR = 18;
constexpr std::size_t KEYPOINT_OFFSET = 4;
constexpr float SCORE_CLIP = 100.0F;
constexpr float MIN_SCORE = 0.5F;
constexpr float SUPPRESSION_OVERLAP = 0.3F;

struct AnchorLayer
{
    int stride;
    int anchorsPerCell;
};

// ! mediapipe lists 4 ssd layers (strides 8, 16, 16, 16), the three stride-16 layers share one grid
constexpr std::array<AnchorLayer, 2> ANCHOR_LAYERS = {{
    {.stride = 8, .anchorsPerCell = 2},
    {.stride = 16, .anchorsPerCell = 6},
}};

[[nodiscard]] auto sigmoid(
    float value
) -> float
{
    return 1.0F / (1.0F + std::exp(-std::clamp(value, -SCORE_CLIP, SCORE_CLIP)));
}

[[nodiscard]] auto decodeOne(
    const std::vector<float>& regressors,
    float score,
    std::size_t index,
    cv::Point2f anchor,
    const ufeel::internal::Letterbox& letterbox
) -> ufeel::internal::PalmDetection
{
    auto const offset = index * VALUES_PER_ANCHOR;
    auto const value = [&](std::size_t at) -> float {
        return regressors.at(offset + at) / static_cast<float>(INPUT_SIZE);
    };
    cv::Point2f const center(value(0) + anchor.x, value(1) + anchor.y);
    cv::Point2f const half(value(2) * 0.5F, value(3) * 0.5F);

    ufeel::internal::PalmDetection palm;
    palm.score = score;
    auto const topLeft = letterbox.toFrame(center - half);
    auto const bottomRight = letterbox.toFrame(center + half);
    palm.box = cv::Rect2f(topLeft, bottomRight);
    for (std::size_t keypoint = 0; keypoint < palm.keypoints.size(); ++keypoint)
    {
        auto const at = KEYPOINT_OFFSET + (keypoint * 2);
        palm.keypoints.at(keypoint) =
            letterbox.toFrame({value(at) + anchor.x, value(at + 1) + anchor.y});
    }
    return palm;
}

[[nodiscard]] auto mergeWeighted(
    const std::vector<ufeel::internal::PalmDetection>& group
) -> ufeel::internal::PalmDetection
{
    float total = 0.0F;
    cv::Point2f topLeft;
    cv::Point2f bottomRight;
    std::array<cv::Point2f, ufeel::internal::PALM_KEYPOINT_COUNT> keypoints{};
    for (auto const& palm : group)
    {
        total += palm.score;
        topLeft += palm.box.tl() * palm.score;
        bottomRight += palm.box.br() * palm.score;
        for (std::size_t keypoint = 0; keypoint < keypoints.size(); ++keypoint)
        {
            keypoints.at(keypoint) += palm.keypoints.at(keypoint) * palm.score;
        }
    }

    ufeel::internal::PalmDetection merged;
    merged.score = group.front().score;
    merged.box = cv::Rect2f(topLeft / total, bottomRight / total);
    for (std::size_t keypoint = 0; keypoint < keypoints.size(); ++keypoint)
    {
        merged.keypoints.at(keypoint) = keypoints.at(keypoint) / total;
    }
    return merged;
}

} // namespace

auto ufeel::internal::Letterbox::toFrame(
    cv::Point2f normalized
) const -> cv::Point2f
{
    return {
        ((normalized.x * inputSize) - padding.x) / scale,
        ((normalized.y * inputSize) - padding.y) / scale,
    };
}

auto ufeel::internal::palmAnchors() -> std::vector<cv::Point2f>
{
    std::vector<cv::Point2f> anchors;
    anchors.reserve(ANCHOR_COUNT);
    for (auto const& layer : ANCHOR_LAYERS)
    {
        int const cells = INPUT_SIZE / layer.stride;
        for (int y = 0; y < cells; ++y)
        {
            for (int x = 0; x < cells; ++x)
            {
                cv::Point2f const anchor(
                    (static_cast<float>(x) + 0.5F) / static_cast<float>(cells),
                    (static_cast<float>(y) + 0.5F) / static_cast<float>(cells)
                );
                anchors.insert(
                    anchors.end(), static_cast<std::size_t>(layer.anchorsPerCell), anchor
                );
            }
        }
    }
    return anchors;
}

auto ufeel::internal::decodePalms(
    const std::vector<float>& regressors,
    const std::vector<float>& scores,
    const std::vector<cv::Point2f>& anchors,
    const Letterbox& letterbox
) -> std::vector<PalmDetection>
{
    auto const count = std::min(anchors.size(), scores.size());
    if (regressors.size() < count * VALUES_PER_ANCHOR || letterbox.scale <= 0.0F)
    {
        return {};
    }

    std::vector<PalmDetection> candidates;
    for (std::size_t index = 0; index < count; ++index)
    {
        float const score = sigmoid(scores.at(index));
        if (score >= MIN_SCORE)
        {
            candidates.push_back(decodeOne(regressors, score, index, anchors.at(index), letterbox));
        }
    }
    std::ranges::sort(
        candidates, [](const PalmDetection& first, const PalmDetection& second) -> bool {
            return first.score > second.score;
        }
    );

    std::vector<PalmDetection> palms;
    while (!candidates.empty())
    {
        auto const best = candidates.front();
        std::vector<PalmDetection> group = {best};
        std::vector<PalmDetection> rest;
        for (auto const& candidate : candidates | std::views::drop(1))
        {
            (intersectionOverUnion(best.box, candidate.box) > SUPPRESSION_OVERLAP ? group : rest)
                .push_back(candidate);
        }
        palms.push_back(mergeWeighted(group));
        candidates = std::move(rest);
    }
    return palms;
}

ufeel::internal::PalmDetectionModel::PalmDetectionModel(
    const std::string& modelDirectory
)
    : model_(modelDirectory + "/palm_detection_full.tflite", INFERENCE_THREADS)
    , anchors_(palmAnchors())
{
    model_.setImageInputRange(0.0F, 1.0F);
    if (model_.getOutputSize(0) != ANCHOR_COUNT * VALUES_PER_ANCHOR * sizeof(float) ||
        model_.getOutputSize(1) != ANCHOR_COUNT * sizeof(float))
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

    Letterbox letterbox;
    letterbox.inputSize = static_cast<float>(INPUT_SIZE);
    letterbox.scale = std::min(
        letterbox.inputSize / static_cast<float>(frame.cols),
        letterbox.inputSize / static_cast<float>(frame.rows)
    );
    letterbox.padding = {
        (letterbox.inputSize - (static_cast<float>(frame.cols) * letterbox.scale)) * 0.5F,
        (letterbox.inputSize - (static_cast<float>(frame.rows) * letterbox.scale)) * 0.5F,
    };
    cv::Mat const frameToInput =
        (cv::Mat_<double>(2, 3) << letterbox.scale,
         0.0,
         letterbox.padding.x,
         0.0,
         letterbox.scale,
         letterbox.padding.y);
    cv::Mat input;
    cv::warpAffine(
        frame,
        input,
        frameToInput,
        cv::Size(INPUT_SIZE, INPUT_SIZE),
        cv::INTER_LINEAR,
        cv::BORDER_CONSTANT,
        cv::Scalar::all(0)
    );
    model_.loadImageToInput(input, 0);
    model_.runInference();

    auto const* const regressorData = model_.getOutputData(0);
    auto const* const scoreData = model_.getOutputData(1);
    std::vector<float> const regressors(
        regressorData, regressorData + (ANCHOR_COUNT * VALUES_PER_ANCHOR)
    );
    std::vector<float> const scores(scoreData, scoreData + ANCHOR_COUNT);
    return decodePalms(regressors, scores, anchors_, letterbox);
}
