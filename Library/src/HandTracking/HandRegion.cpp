#include "HandTracking/HandRegion.hpp"

#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

namespace
{

constexpr int WRIST_KEYPOINT = 0;
constexpr int MIDDLE_FINGER_KEYPOINT = 2;
constexpr float PALM_REGION_SCALE = 2.6F;
constexpr float PALM_REGION_SHIFT = -0.5F;
constexpr float LANDMARK_REGION_SCALE = 2.0F;
constexpr float LANDMARK_REGION_SHIFT = -0.1F;
constexpr std::array<std::size_t, 12> REGION_LANDMARKS = {0, 1, 2, 3, 5, 6, 9, 10, 13, 14, 17, 18};
constexpr std::size_t WRIST = 0;
constexpr std::size_t INDEX_BASE = 5;
constexpr std::size_t MIDDLE_BASE = 9;
constexpr std::size_t RING_BASE = 13;

[[nodiscard]] auto rotationFrom(
    cv::Point2f wrist, cv::Point2f fingers
) -> float
{
    return ufeel::internal::normalizeRadians(
        (std::numbers::pi_v<float> * 0.5F) - std::atan2(-(fingers.y - wrist.y), fingers.x - wrist.x)
    );
}

[[nodiscard]] auto transformRegion(
    cv::Point2f center, float width, float height, float angle, float scale, float shift
) -> ufeel::internal::CropRegion
{
    center.x -= height * shift * std::sin(angle);
    center.y += height * shift * std::cos(angle);
    return {.center = center, .size = std::max(width, height) * scale, .angle = angle};
}

} // namespace

auto ufeel::internal::regionFromPalm(
    const PalmDetection& palm
) -> CropRegion
{
    if (palm.box.width <= 0.0F || palm.box.height <= 0.0F)
    {
        return {};
    }
    auto const center = (palm.box.tl() + palm.box.br()) * 0.5F;
    auto const angle =
        rotationFrom(palm.keypoints.at(WRIST_KEYPOINT), palm.keypoints.at(MIDDLE_FINGER_KEYPOINT));
    return transformRegion(
        center, palm.box.width, palm.box.height, angle, PALM_REGION_SCALE, PALM_REGION_SHIFT
    );
}

auto ufeel::internal::regionFromLandmarks(
    const std::array<cv::Point3f, HAND_LANDMARK_COUNT>& landmarks
) -> CropRegion
{
    auto const point = [&landmarks](std::size_t index) -> cv::Point2f {
        return {landmarks.at(index).x, landmarks.at(index).y};
    };
    auto const knuckles =
        (((point(INDEX_BASE) + point(RING_BASE)) * 0.5F) + point(MIDDLE_BASE)) * 0.5F;
    float const angle = rotationFrom(point(WRIST), knuckles);

    cv::Point2f minimum(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
    cv::Point2f maximum(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
    for (auto const index : REGION_LANDMARKS)
    {
        auto const value = point(index);
        minimum = {std::min(minimum.x, value.x), std::min(minimum.y, value.y)};
        maximum = {std::max(maximum.x, value.x), std::max(maximum.y, value.y)};
    }
    auto const alignedCenter = (minimum + maximum) * 0.5F;

    float const cosine = std::cos(-angle);
    float const sine = std::sin(-angle);
    minimum = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    maximum = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (auto const index : REGION_LANDMARKS)
    {
        auto const offset = point(index) - alignedCenter;
        cv::Point2f const projected(
            (offset.x * cosine) - (offset.y * sine), (offset.x * sine) + (offset.y * cosine)
        );
        minimum = {std::min(minimum.x, projected.x), std::min(minimum.y, projected.y)};
        maximum = {std::max(maximum.x, projected.x), std::max(maximum.y, projected.y)};
    }
    auto const projectedCenter = (minimum + maximum) * 0.5F;
    cv::Point2f const center(
        (projectedCenter.x * std::cos(angle)) - (projectedCenter.y * std::sin(angle)) +
            alignedCenter.x,
        (projectedCenter.x * std::sin(angle)) + (projectedCenter.y * std::cos(angle)) +
            alignedCenter.y
    );
    if (!isFinite({center.x, center.y, 0.0F}))
    {
        return {};
    }
    return transformRegion(
        center,
        maximum.x - minimum.x,
        maximum.y - minimum.y,
        angle,
        LANDMARK_REGION_SCALE,
        LANDMARK_REGION_SHIFT
    );
}
