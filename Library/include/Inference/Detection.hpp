#ifndef INFERENCE_DETECTION_HPP
#define INFERENCE_DETECTION_HPP

#include "Inference/CropRegion.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

namespace ufeel::internal
{

template <std::size_t Keypoints> struct Detection
{
    float score = 0.0F;
    cv::Rect2f box;
    std::array<cv::Point2f, Keypoints> keypoints{};
};

struct Letterbox
{
    float inputSize = 0.0F;
    float scale = 1.0F;
    cv::Point2f padding;

    [[nodiscard]] auto toFrame(cv::Point2f normalized) const -> cv::Point2f;

    [[nodiscard]] static auto of(cv::Size frame, int inputSize) -> Letterbox;
    [[nodiscard]] auto apply(const cv::Mat& frame) const -> cv::Mat;
};

struct AnchorLayer
{
    int stride;
    int anchorsPerCell;
};

[[nodiscard]] auto anchorCenters(int inputSize, std::span<const AnchorLayer> layers)
    -> std::vector<cv::Point2f>;

[[nodiscard]] auto sigmoid(float value) -> float;

template <std::size_t Keypoints>
[[nodiscard]] auto mergeWeighted(
    const std::vector<Detection<Keypoints>>& group
) -> Detection<Keypoints>
{
    float total = 0.0F;
    cv::Point2f topLeft;
    cv::Point2f bottomRight;
    Detection<Keypoints> merged;
    for (auto const& detection : group)
    {
        total += detection.score;
        topLeft += detection.box.tl() * detection.score;
        bottomRight += detection.box.br() * detection.score;
        for (std::size_t keypoint = 0; keypoint < Keypoints; ++keypoint)
        {
            merged.keypoints.at(keypoint) += detection.keypoints.at(keypoint) * detection.score;
        }
    }

    merged.score = group.front().score;
    merged.box = cv::Rect2f(topLeft / total, bottomRight / total);
    for (auto& keypoint : merged.keypoints)
    {
        keypoint /= total;
    }
    return merged;
}

template <std::size_t Keypoints>
[[nodiscard]] auto decodeDetections(
    std::span<const float> regressors,
    std::span<const float> scores,
    const std::vector<cv::Point2f>& anchors,
    const Letterbox& letterbox
) -> std::vector<Detection<Keypoints>>
{
    constexpr float minimumScore = 0.5F;
    constexpr float suppressionOverlap = 0.3F;
    constexpr std::size_t boxValues = 4;
    constexpr std::size_t valuesPerAnchor = boxValues + (Keypoints * 2);

    auto const count = std::min(anchors.size(), scores.size());
    if (regressors.size() < count * valuesPerAnchor || letterbox.scale <= 0.0F)
    {
        return {};
    }

    auto const* const rawScores = scores.data();
    std::vector<Detection<Keypoints>> candidates;
    for (std::size_t index = 0; index < count; ++index)
    {
        float const score = sigmoid(rawScores[index]);
        if (score < minimumScore)
        {
            continue;
        }

        auto const* const values = regressors.data() + (index * valuesPerAnchor);
        auto const point = [&](std::size_t at) -> cv::Point2f {
            return cv::Point2f(values[at], values[at + 1]) / letterbox.inputSize;
        };
        auto const center = point(0) + anchors.at(index);
        auto const half = point(2) * 0.5F;
        Detection<Keypoints> detection;
        detection.score = score;
        detection.box =
            cv::Rect2f(letterbox.toFrame(center - half), letterbox.toFrame(center + half));
        for (std::size_t keypoint = 0; keypoint < Keypoints; ++keypoint)
        {
            detection.keypoints.at(keypoint) =
                letterbox.toFrame(point(boxValues + (keypoint * 2)) + anchors.at(index));
        }
        candidates.push_back(detection);
    }
    std::ranges::sort(candidates, std::ranges::greater{}, &Detection<Keypoints>::score);

    std::vector<Detection<Keypoints>> detections;
    while (!candidates.empty())
    {
        auto const best = candidates.front();
        std::vector<Detection<Keypoints>> group = {best};
        std::vector<Detection<Keypoints>> rest;
        for (auto const& candidate : candidates | std::views::drop(1))
        {
            (intersectionOverUnion(best.box, candidate.box) > suppressionOverlap ? group : rest)
                .push_back(candidate);
        }
        detections.push_back(mergeWeighted(group));
        candidates = std::move(rest);
    }
    return detections;
}

} // namespace ufeel::internal

#endif // INFERENCE_DETECTION_HPP
