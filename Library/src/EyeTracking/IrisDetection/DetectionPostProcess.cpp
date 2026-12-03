#include "EyeTracking/IrisDetection/DetectionPostProcess.hpp"

#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

static auto generateAnchors(
    my::AnchorOptions options
) -> std::vector<cv::Rect2f>
{
    std::vector<cv::Rect2f> anchors;
    for (int i = 0; i < NUM_SIZES; ++i)
    {
        auto size = options.sizes[i];
        auto numLayer = options.numLayers[i];

        for (auto y = 0; y < size; ++y)
        {
            for (auto x = 0; x < size; ++x)
            {
                float const xCenter =
                    (static_cast<float>(x) + options.offsetX) / static_cast<float>(size);
                float const yCenter =
                    (static_cast<float>(y) + options.offsetY) / static_cast<float>(size);
                float const w = 1.f;
                float const h = 1.f;
                anchors.insert(
                    anchors.end(),
                    numLayer,
                    cv::Rect2f(xCenter - (w / 2.f), yCenter - (h / 2.f), w, h)
                );
            }
        }
    }
    return anchors;
}

my::DetectionPostProcess::DetectionPostProcess()
    : anchors_(generateAnchors(AnchorOptions()))
{
}

auto my::DetectionPostProcess::decodeBox(
    const std::vector<float>& rawBoxes, int index
) const -> cv::Rect2f
{
    auto anchor = anchors_.at(index);
    auto center = (anchor.tl() + anchor.br()) * 0.5;

    auto boxOffset = index * NUM_COORD;
    float cx = rawBoxes.at(boxOffset);
    float cy = rawBoxes.at(boxOffset + 1);
    float w = rawBoxes.at(boxOffset + 2);
    float h = rawBoxes.at(boxOffset + 3);

    cx = (cx / DETECTION_SIZE * anchor.width) + center.x;
    cy = (cy / DETECTION_SIZE * anchor.height) + center.y;
    w = w / DETECTION_SIZE * anchor.width;
    h = h / DETECTION_SIZE * anchor.height;

    return {cx - (w / 2), cy - (h / 2), w, h};
}

auto my::DetectionPostProcess::decodeKeypoints(
    const std::vector<float>& rawBoxes, int index
) const -> std::array<cv::Point2f, NUM_KEYPOINTS>
{
    auto const anchor = anchors_.at(index);
    auto const center = (anchor.tl() + anchor.br()) * 0.5;
    auto const boxOffset = static_cast<std::size_t>(index) * NUM_COORD;
    std::array<cv::Point2f, NUM_KEYPOINTS> keypoints{};
    for (std::size_t keypoint = 0; keypoint < keypoints.size(); ++keypoint)
    {
        auto const offset = boxOffset + 4 + (keypoint * 2);
        keypoints.at(keypoint) = {
            (rawBoxes.at(offset) / DETECTION_SIZE * anchor.width) + center.x,
            (rawBoxes.at(offset + 1) / DETECTION_SIZE * anchor.height) + center.y,
        };
    }
    return keypoints;
}

auto my::DetectionPostProcess::getHighestScoreDetection(
    const std::vector<float>& rawBoxes, const std::vector<float>& scores
) const -> my::Detection
{
    my::Detection detection;
    int best = -1;
    for (int i = 0; i < NUM_BOXES; i++)
    {
        if (scores.at(i) > std::max(MIN_THRESHOLD, detection.score))
        {
            auto data = decodeBox(rawBoxes, i);
            detection = my::Detection(scores.at(i), CLASS_ID, data);
            best = i;
        }
    }
    if (best >= 0)
    {
        detection.keypoints = decodeKeypoints(rawBoxes, best);
    }
    return detection;
}
