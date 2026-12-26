#include "HandTracking/HandFingers.hpp"

#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace
{

// ! a relaxed open finger already bends about 1.2 rad between the wrist and its tip
constexpr float FINGER_OPEN_BEND = 1.2F;
constexpr float FINGER_FULL_BEND = 3.6F;
constexpr float THUMB_OPEN_BEND = 0.4F;
constexpr float THUMB_FULL_BEND = 1.8F;
constexpr float EXTENDED_CURL = 0.4F;
constexpr float MINIMUM_LENGTH = 1e-6F;
constexpr float PALM_WIDTH_TO_LENGTH = 1.25F;
constexpr std::size_t JOINTS_PER_FINGER = 4;

[[nodiscard]] auto angleBetween(
    cv::Point3f first, cv::Point3f second
) -> float
{
    double const lengths = cv::norm(first) * cv::norm(second);
    if (lengths < MINIMUM_LENGTH)
    {
        return 0.0F;
    }
    return static_cast<float>(std::acos(std::clamp(first.dot(second) / lengths, -1.0, 1.0)));
}

[[nodiscard]] auto curlFrom(
    float bend, float open, float full
) -> float
{
    return std::clamp((bend - open) / (full - open), 0.0F, 1.0F);
}

[[nodiscard]] auto distance(
    cv::Point3f first, cv::Point3f second
) -> float
{
    return static_cast<float>(cv::norm(first - second));
}

[[nodiscard]] auto bend(
    const ufeel::internal::HandPoints& world, std::size_t base, std::size_t fromJoint
) -> float
{
    float total = 0.0F;
    for (std::size_t joint = fromJoint; joint + 1 < base + JOINTS_PER_FINGER; ++joint)
    {
        auto const previous =
            joint == base ? world.at(ufeel::internal::landmark::WRIST) : world.at(joint - 1);
        total += angleBetween(world.at(joint) - previous, world.at(joint + 1) - world.at(joint));
    }
    return total;
}

} // namespace

auto ufeel::internal::fingerState(
    const HandPoints& world
) -> HandFingerState
{
    HandFingerState state;

    float const thumbBend = bend(world, landmark::THUMB_BASE, landmark::THUMB_BASE + 1);
    state.curl.at(0) = curlFrom(thumbBend, THUMB_OPEN_BEND, THUMB_FULL_BEND);
    bool const thumbAway =
        distance(world.at(landmark::THUMB_TIP), world.at(landmark::INDEX_BASE)) >
        distance(world.at(landmark::THUMB_TIP - 1), world.at(landmark::INDEX_BASE));
    if (state.curl.at(0) < EXTENDED_CURL && thumbAway)
    {
        state.extended |= HandFingerThumb;
    }

    for (std::size_t finger = 1; finger < HAND_FINGER_COUNT; ++finger)
    {
        auto const base = landmark::INDEX_BASE + ((finger - 1) * JOINTS_PER_FINGER);
        state.curl.at(finger) =
            curlFrom(bend(world, base, base), FINGER_OPEN_BEND, FINGER_FULL_BEND);
        if (state.curl.at(finger) < EXTENDED_CURL)
        {
            state.extended |= std::uint32_t{1} << finger;
        }
    }
    return state;
}

auto ufeel::internal::palmLength(
    const HandPoints& points
) -> float
{
    return distance(points.at(landmark::WRIST), points.at(landmark::MIDDLE_BASE));
}

auto ufeel::internal::handScale(
    const HandPoints& image
) -> float
{
    // ! a palm tilted toward the camera looks short but keeps its width
    return std::max(
        palmLength(image),
        PALM_WIDTH_TO_LENGTH *
            distance(image.at(landmark::INDEX_BASE), image.at(landmark::PINKY_BASE))
    );
}

auto ufeel::internal::pinchDistance(
    const HandPoints& image
) -> float
{
    float const palm = handScale(image);
    if (palm < MINIMUM_LENGTH)
    {
        return 0.0F;
    }
    return distance(image.at(landmark::THUMB_TIP), image.at(landmark::INDEX_TIP)) / palm;
}

auto ufeel::internal::palmCenter(
    const HandPoints& points
) -> cv::Point2f
{
    cv::Point2f center;
    for (auto const index : {
             landmark::WRIST,
             landmark::INDEX_BASE,
             landmark::MIDDLE_BASE,
             landmark::RING_BASE,
             landmark::PINKY_BASE,
         })
    {
        center += cv::Point2f(points.at(index).x, points.at(index).y);
    }
    return center * 0.2F;
}
