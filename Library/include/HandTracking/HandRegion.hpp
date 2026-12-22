#ifndef HANDTRACKING_HANDREGION_HPP
#define HANDTRACKING_HANDREGION_HPP

#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>

namespace ufeel::internal
{

constexpr std::size_t PALM_KEYPOINT_COUNT = 7;

struct PalmDetection
{
    float score = 0.0F;
    cv::Rect2f box;
    std::array<cv::Point2f, PALM_KEYPOINT_COUNT> keypoints{};
};

struct HandRegion
{
    cv::Point2f center;
    float size = 0.0F;
    float angle = 0.0F;

    [[nodiscard]] auto empty() const -> bool;
    [[nodiscard]] auto boundingRect() const -> cv::Rect2f;
    [[nodiscard]] auto imageToCrop(cv::Size outputSize) const -> cv::Mat;

    [[nodiscard]] static auto fromPalm(const PalmDetection& palm) -> HandRegion;
    [[nodiscard]] static auto
    fromLandmarks(const std::array<cv::Point3f, HAND_LANDMARK_COUNT>& landmarks) -> HandRegion;
};

[[nodiscard]] auto intersectionOverUnion(const cv::Rect2f& first, const cv::Rect2f& second)
    -> float;

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDREGION_HPP
