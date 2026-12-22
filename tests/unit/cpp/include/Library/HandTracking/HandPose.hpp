#ifndef LIBRARY_HANDTRACKING_HANDPOSE_HPP
#define LIBRARY_HANDTRACKING_HANDPOSE_HPP

#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandLandmarkModel.hpp"
#include "opencv2/core/types.hpp"

#include <cmath>
#include <cstddef>

namespace hand_pose
{

enum class Pose : unsigned char
{
    Open,
    Pinch,
    Fist,
};

constexpr float WORLD_PALM_METRES = 0.09F;

[[nodiscard]] inline auto palmUnits(
    Pose pose
) -> ufeel::internal::HandPoints
{
    ufeel::internal::HandPoints points = {{
        {0.0F, 0.0F, 0.0F},     {-0.3F, -0.15F, 0.0F},  {-0.55F, -0.3F, 0.0F},
        {-0.75F, -0.42F, 0.0F}, {-0.95F, -0.54F, 0.0F}, {-0.3F, -0.95F, 0.0F},
        {-0.32F, -1.35F, 0.0F}, {-0.34F, -1.6F, 0.0F},  {-0.36F, -1.85F, 0.0F},
        {0.0F, -1.0F, 0.0F},    {0.0F, -1.45F, 0.0F},   {0.0F, -1.75F, 0.0F},
        {0.0F, -2.0F, 0.0F},    {0.25F, -0.95F, 0.0F},  {0.27F, -1.35F, 0.0F},
        {0.29F, -1.6F, 0.0F},   {0.31F, -1.8F, 0.0F},   {0.48F, -0.85F, 0.0F},
        {0.52F, -1.15F, 0.0F},  {0.55F, -1.35F, 0.0F},  {0.58F, -1.5F, 0.0F},
    }};

    if (pose == Pose::Pinch)
    {
        points.at(2) = {-0.5F, -0.4F, 0.0F};
        points.at(3) = {-0.62F, -0.7F, 0.0F};
        points.at(4) = {-0.68F, -1.0F, 0.0F};
        points.at(6) = {-0.45F, -1.25F, 0.0F};
        points.at(7) = {-0.6F, -1.2F, 0.0F};
        points.at(8) = {-0.68F, -1.05F, 0.0F};
    }
    else if (pose == Pose::Fist)
    {
        points.at(2) = {-0.45F, -0.45F, -0.1F};
        points.at(3) = {-0.3F, -0.65F, -0.3F};
        points.at(4) = {-0.1F, -0.7F, -0.35F};
        for (std::size_t base = 5; base <= 17; base += 4)
        {
            auto const knuckle = points.at(base);
            points.at(base + 1) = knuckle + cv::Point3f(0.0F, -0.3F, 0.0F);
            points.at(base + 2) = knuckle + cv::Point3f(0.0F, -0.25F, -0.3F);
            points.at(base + 3) = knuckle + cv::Point3f(0.0F, 0.0F, -0.3F);
        }
    }
    return points;
}

[[nodiscard]] inline auto image(
    Pose pose, cv::Point2f wrist, float palmPixels
) -> ufeel::internal::HandPoints
{
    auto points = palmUnits(pose);
    for (auto& point : points)
    {
        point = {
            wrist.x + (point.x * palmPixels),
            wrist.y + (point.y * palmPixels),
            point.z * palmPixels};
    }
    return points;
}

[[nodiscard]] inline auto world(
    Pose pose
) -> ufeel::internal::HandPoints
{
    auto points = palmUnits(pose);
    auto const center = points.at(ufeel::internal::landmark::MIDDLE_BASE) * 0.5F;
    for (auto& point : points)
    {
        point = (point - center) * WORLD_PALM_METRES;
    }
    return points;
}

[[nodiscard]] inline auto observation(
    Pose pose, cv::Point2f wrist, float palmPixels, float rightHandScore = 0.9F
) -> ufeel::internal::HandObservation
{
    return {
        .image = image(pose, wrist, palmPixels),
        .world = world(pose),
        .presence = 1.0F,
        .rightHandScore = rightHandScore,
    };
}

} // namespace hand_pose

#endif // LIBRARY_HANDTRACKING_HANDPOSE_HPP
