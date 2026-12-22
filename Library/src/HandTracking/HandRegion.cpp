#include "HandTracking/HandRegion.hpp"

#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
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

[[nodiscard]] auto normalizeRadians(
    float angle
) -> float
{
    constexpr float twoPi = 2.0F * std::numbers::pi_v<float>;
    return angle - (twoPi * std::floor((angle + std::numbers::pi_v<float>) / twoPi));
}

[[nodiscard]] auto rotationFrom(
    cv::Point2f wrist, cv::Point2f fingers
) -> float
{
    return normalizeRadians(
        (std::numbers::pi_v<float> * 0.5F) - std::atan2(-(fingers.y - wrist.y), fingers.x - wrist.x)
    );
}

[[nodiscard]] auto transformRegion(
    cv::Point2f center, float width, float height, float angle, float scale, float shift
) -> ufeel::internal::HandRegion
{
    center.x -= height * shift * std::sin(angle);
    center.y += height * shift * std::cos(angle);
    return {.center = center, .size = std::max(width, height) * scale, .angle = angle};
}

[[nodiscard]] auto isFinite(
    cv::Point2f point
) -> bool
{
    return std::isfinite(point.x) && std::isfinite(point.y);
}

} // namespace

auto ufeel::internal::HandRegion::empty() const -> bool
{
    return !(size >= 1.0F) || !isFinite(center) || !std::isfinite(angle);
}

auto ufeel::internal::HandRegion::boundingRect() const -> cv::Rect2f
{
    if (empty())
    {
        return {};
    }
    return cv::RotatedRect(
               center, cv::Size2f(size, size), angle * 180.0F / std::numbers::pi_v<float>
    )
        .boundingRect2f();
}

auto ufeel::internal::HandRegion::imageToCrop(
    cv::Size outputSize
) const -> cv::Mat
{
    if (empty() || outputSize.width <= 0 || outputSize.height <= 0)
    {
        return {};
    }
    double const cosine = std::cos(angle);
    double const sine = std::sin(angle);
    double const scaleX = outputSize.width / static_cast<double>(size);
    double const scaleY = outputSize.height / static_cast<double>(size);
    cv::Mat transform(2, 3, CV_64F);
    transform.at<double>(0, 0) = scaleX * cosine;
    transform.at<double>(0, 1) = scaleX * sine;
    transform.at<double>(1, 0) = -scaleY * sine;
    transform.at<double>(1, 1) = scaleY * cosine;
    transform.at<double>(0, 2) = (outputSize.width / 2.0) -
                                 (transform.at<double>(0, 0) * center.x) -
                                 (transform.at<double>(0, 1) * center.y);
    transform.at<double>(1, 2) = (outputSize.height / 2.0) -
                                 (transform.at<double>(1, 0) * center.x) -
                                 (transform.at<double>(1, 1) * center.y);
    return transform;
}

auto ufeel::internal::HandRegion::fromPalm(
    const PalmDetection& palm
) -> HandRegion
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

auto ufeel::internal::HandRegion::fromLandmarks(
    const std::array<cv::Point3f, HAND_LANDMARK_COUNT>& landmarks
) -> HandRegion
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
    if (!isFinite(center))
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

auto ufeel::internal::intersectionOverUnion(
    const cv::Rect2f& first, const cv::Rect2f& second
) -> float
{
    float const overlap = (first & second).area();
    float const combined = first.area() + second.area() - overlap;
    return combined > 0.0F ? overlap / combined : 0.0F;
}
