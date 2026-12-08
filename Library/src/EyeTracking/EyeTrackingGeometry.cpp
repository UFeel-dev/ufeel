#include "EyeTracking/EyeTrackingGeometry.hpp"

#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>

namespace
{

constexpr std::array<std::pair<int, int>, 10> SYMMETRIC_PAIRS{{
    {33, 263},
    {133, 362},
    {234, 454},
    {127, 356},
    {116, 345},
    {50, 280},
    {21, 251},
    {54, 284},
    {103, 332},
    {67, 297},
}};
constexpr std::size_t FIRST_LOWER_PAIR = 0;
constexpr std::size_t LOWER_PAIR_COUNT = 6;
constexpr std::array<int, 3> UPPER_MIDLINE{10, 151, 9};
constexpr double EYEBALL_DEPTH = 0.16;
constexpr double EYEBALL_RADIUS = 0.36;
constexpr double MINIMUM_AXIS_LENGTH = 1.0e-6;
constexpr double MINIMUM_EYE_WIDTH = 2.0;
constexpr double MAXIMUM_IRIS_OFFSET = 0.98;

[[nodiscard]] auto vectorOf(
    cv::Point3f point
) -> cv::Vec3d
{
    return {point.x, point.y, point.z};
}

[[nodiscard]] auto isFinite(
    const cv::Vec3d& value
) -> bool
{
    return std::isfinite(value(0)) && std::isfinite(value(1)) && std::isfinite(value(2));
}

[[nodiscard]] auto normalized(
    const cv::Vec3d& value
) -> std::optional<cv::Vec3d>
{
    double const length = cv::norm(value);
    if (!std::isfinite(length) || length < MINIMUM_AXIS_LENGTH)
    {
        return std::nullopt;
    }
    return value * (1.0 / length);
}

} // namespace

auto HeadPose::toHead(
    const cv::Vec3d& point
) const -> cv::Vec3d
{
    cv::Vec3d const offset = point - origin;
    return cv::Vec3d(offset.dot(right), offset.dot(down), offset.dot(back)) * (1.0 / scale);
}

auto HeadPose::toImage(
    const cv::Vec3d& point
) const -> cv::Vec3d
{
    return origin + (((right * point(0)) + (down * point(1)) + (back * point(2))) * scale);
}

auto yawOf(
    const cv::Vec3d& direction
) -> double
{
    return std::atan2(direction(0), -direction(2));
}

auto pitchOf(
    const cv::Vec3d& direction
) -> double
{
    return std::atan2(direction(1), std::hypot(direction(0), direction(2)));
}

auto directionOf(
    double yaw, double pitch
) -> cv::Vec3d
{
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}

auto estimateHeadPose(
    const FaceLandmarkLookup& landmark
) -> std::optional<HeadPose>
{
    cv::Vec3d across;
    cv::Vec3d lower;
    cv::Vec3d upper;
    cv::Vec3d centroid;
    std::array<cv::Vec3d, (SYMMETRIC_PAIRS.size() * 2) + UPPER_MIDLINE.size()> points{};
    std::size_t pointCount = 0;

    for (std::size_t pair = 0; pair < SYMMETRIC_PAIRS.size(); ++pair)
    {
        auto const right = vectorOf(landmark(SYMMETRIC_PAIRS.at(pair).first));
        auto const left = vectorOf(landmark(SYMMETRIC_PAIRS.at(pair).second));
        if (!isFinite(right) || !isFinite(left))
        {
            return std::nullopt;
        }
        across += left - right;
        auto const middle = (left + right) * 0.5;
        if (pair >= FIRST_LOWER_PAIR && pair < FIRST_LOWER_PAIR + LOWER_PAIR_COUNT)
        {
            lower += middle;
        }
        else
        {
            upper += middle;
        }
        points.at(pointCount++) = right;
        points.at(pointCount++) = left;
    }
    for (int const index : UPPER_MIDLINE)
    {
        auto const point = vectorOf(landmark(index));
        if (!isFinite(point))
        {
            return std::nullopt;
        }
        upper += point;
        points.at(pointCount++) = point;
    }

    constexpr auto upperCount =
        static_cast<double>(SYMMETRIC_PAIRS.size() - LOWER_PAIR_COUNT + UPPER_MIDLINE.size());
    auto const right = normalized(across);
    if (!right)
    {
        return std::nullopt;
    }
    cv::Vec3d vertical =
        (lower * (1.0 / static_cast<double>(LOWER_PAIR_COUNT))) - (upper * (1.0 / upperCount));
    vertical -= *right * vertical.dot(*right);
    auto const down = normalized(vertical);
    if (!down)
    {
        return std::nullopt;
    }
    auto const back = normalized(right->cross(*down));
    if (!back)
    {
        return std::nullopt;
    }

    for (auto const& point : points)
    {
        centroid += point;
    }
    centroid *= 1.0 / static_cast<double>(pointCount);
    double spread = 0.0;
    for (auto const& point : points)
    {
        spread += (point - centroid).dot(point - centroid);
    }
    double const scale = std::sqrt(spread / static_cast<double>(pointCount));
    if (!std::isfinite(scale) || scale < MINIMUM_EYE_WIDTH)
    {
        return std::nullopt;
    }

    cv::Vec3d const forward = -*back;
    return HeadPose{
        .origin = centroid,
        .right = *right,
        .down = *down,
        .back = *back,
        .yaw = yawOf(forward),
        .pitch = pitchOf(forward),
        .roll = std::atan2((*right)(1), (*right)(0)),
        .scale = scale,
    };
}

auto measureEyeball(
    const HeadPose& head,
    cv::Point3f outerCorner,
    cv::Point3f innerCorner,
    cv::Point2f contourCorner1,
    cv::Point2f contourCorner2
) -> std::optional<Eyeball>
{
    auto const outer = vectorOf(outerCorner);
    auto const inner = vectorOf(innerCorner);
    double const width = cv::norm(outer - inner);
    cv::Point2f const contourMiddle = (contourCorner1 + contourCorner2) * 0.5F;
    if (!isFinite(outer) || !isFinite(inner) || !std::isfinite(width) ||
        width < MINIMUM_EYE_WIDTH || !(head.scale > 0.0) || !std::isfinite(contourMiddle.x) ||
        !std::isfinite(contourMiddle.y))
    {
        return std::nullopt;
    }
    cv::Vec3d middle = (outer + inner) * 0.5;
    middle(0) = (middle(0) + contourMiddle.x) * 0.5;
    middle(1) = (middle(1) + contourMiddle.y) * 0.5;
    cv::Vec3d const center = middle + (head.back * (EYEBALL_DEPTH * width));
    return Eyeball{.center = head.toHead(center), .radius = EYEBALL_RADIUS * width / head.scale};
}

auto estimateEyeGaze(
    const HeadPose& head, const Eyeball& eyeball, cv::Point2f iris
) -> std::optional<EyeGaze>
{
    cv::Vec3d const center = head.toImage(eyeball.center);
    double const radius = eyeball.radius * head.scale;
    if (!isFinite(center) || !std::isfinite(radius) || radius <= 0.0 || !std::isfinite(iris.x) ||
        !std::isfinite(iris.y))
    {
        return std::nullopt;
    }

    cv::Point2d offset(
        static_cast<double>(iris.x) - center(0), static_cast<double>(iris.y) - center(1)
    );
    double const planar = cv::norm(offset);
    if (planar > MAXIMUM_IRIS_OFFSET * radius)
    {
        offset *= MAXIMUM_IRIS_OFFSET * radius / planar;
    }
    double const depth = std::sqrt(std::max((radius * radius) - offset.dot(offset), 0.0));
    cv::Vec3d const direction(offset.x / radius, offset.y / radius, -depth / radius);
    double const inHead = std::acos(std::clamp(direction.dot(-head.back), -1.0, 1.0));
    return EyeGaze{.direction = direction, .inHeadAngle = inHead};
}
