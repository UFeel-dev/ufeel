#include "EyeTracking/EyeAnatomy.hpp"

#include "EyeTracking/EyeTrackingGeometry.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace
{

constexpr double MINIMUM_EYE_VISIBILITY = 0.2;

// ! measured on real video, the iris model barely follows vertical eye movements
constexpr double LID_OFFSET_PER_RADIAN = 0.137;
constexpr double IRIS_OFFSET_PER_RADIAN = 0.071;
constexpr double LID_WEIGHT = 0.8;

struct EyeAngle
{
    double yaw = 0.0;
    double inHeadAngle = 0.0;
};

[[nodiscard]] auto median(
    std::vector<double>& values
) -> double
{
    auto const middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::ranges::nth_element(values, middle);
    return *middle;
}

template <typename Value>
[[nodiscard]] auto medianOf(
    const std::vector<FaceObservation>& observations, Value value
) -> double
{
    std::vector<double> values;
    values.reserve(observations.size());
    for (auto const& observation : observations)
    {
        values.push_back(value(observation));
    }
    return median(values);
}

[[nodiscard]] auto angleOf(
    const FaceObservation& observation, const EyeAnatomy& anatomy, std::size_t eye
) -> std::optional<EyeAngle>
{
    auto const& seen = observation.eyes.at(eye);
    if (!(seen.visibility >= MINIMUM_EYE_VISIBILITY))
    {
        return std::nullopt;
    }
    auto const gaze = estimateEyeGaze(
        observation.head, anatomy.eyeballs.at(eye), seen.iris, observation.view.focalLength()
    );
    if (!gaze)
    {
        return std::nullopt;
    }
    return EyeAngle{
        .yaw = yawOf(gaze->direction),
        .inHeadAngle = gaze->inHeadAngle,
    };
}

[[nodiscard]] auto pitchOffsetOf(
    const FaceObservation& observation
) -> double
{
    double lid = 0.0;
    double iris = 0.0;
    for (auto const& eye : observation.eyes)
    {
        lid += eye.lidOffset / static_cast<double>(EYE_COUNT);
        iris += eye.irisOffset / static_cast<double>(EYE_COUNT);
    }
    return (LID_WEIGHT * lid / LID_OFFSET_PER_RADIAN) +
           ((1.0 - LID_WEIGHT) * iris / IRIS_OFFSET_PER_RADIAN);
}

} // namespace

auto measureEyeAnatomy(
    const std::vector<FaceObservation>& observations
) -> std::optional<EyeAnatomy>
{
    if (observations.empty())
    {
        return std::nullopt;
    }

    EyeAnatomy anatomy;
    for (std::size_t eye = 0; eye < EYE_COUNT; ++eye)
    {
        auto& eyeball = anatomy.eyeballs.at(eye);
        for (int axis = 0; axis < 3; ++axis)
        {
            eyeball.center(axis) =
                medianOf(observations, [eye, axis](const FaceObservation& observation) -> double {
                    return observation.eyes.at(eye).eyeball.center(axis);
                });
        }
        eyeball.radius =
            medianOf(observations, [eye](const FaceObservation& observation) -> double {
                return observation.eyes.at(eye).eyeball.radius;
            });
    }

    anatomy.restingPitch = medianOf(observations, pitchOffsetOf);

    for (std::size_t eye = 0; eye < EYE_COUNT; ++eye)
    {
        std::vector<double> yaws;
        for (auto const& observation : observations)
        {
            if (auto const angle = angleOf(observation, anatomy, eye))
            {
                yaws.push_back(angle->yaw);
            }
        }
        if (!yaws.empty())
        {
            anatomy.restingYaw.at(eye) = median(yaws);
        }
    }
    return anatomy;
}

auto estimateBinocularGaze(
    const FaceObservation& observation, const EyeAnatomy& anatomy
) -> std::optional<BinocularGaze>
{
    BinocularGaze gaze;
    double totalWeight = 0.0;
    for (std::size_t eye = 0; eye < EYE_COUNT; ++eye)
    {
        auto const angle = angleOf(observation, anatomy, eye);
        if (!angle)
        {
            continue;
        }
        double const weight = observation.eyes.at(eye).visibility;
        gaze.yaw += (angle->yaw - anatomy.restingYaw.at(eye)) * weight;
        gaze.inHeadAngle += angle->inHeadAngle * weight;
        totalWeight += weight;
    }
    gaze.eyePitch = pitchOffsetOf(observation) - anatomy.restingPitch;
    if (!(totalWeight > 0.0) || !std::isfinite(gaze.yaw) || !std::isfinite(gaze.eyePitch))
    {
        return std::nullopt;
    }
    gaze.yaw /= totalWeight;
    gaze.inHeadAngle /= totalWeight;
    return gaze;
}

auto EyeAnatomyTracker::update(
    const FaceObservation& observation
) -> const EyeAnatomy&
{
    count_ = std::min(count_ + 1, MEMORY);
    double const rate = 1.0 / static_cast<double>(count_);
    for (std::size_t eye = 0; eye < EYE_COUNT; ++eye)
    {
        auto& known = anatomy_.eyeballs.at(eye);
        auto const& seen = observation.eyes.at(eye).eyeball;
        known.center += (seen.center - known.center) * rate;
        known.radius += (seen.radius - known.radius) * rate;
    }

    auto const left = angleOf(observation, anatomy_, 0);
    auto const right = angleOf(observation, anatomy_, 1);
    if (left && right)
    {
        disparityCount_ = std::min(disparityCount_ + 1, MEMORY);
        double const halfDisparity = (left->yaw - right->yaw) * 0.5;
        auto& known = anatomy_.restingYaw;
        known.at(0) += (halfDisparity - known.at(0)) / static_cast<double>(disparityCount_);
        known.at(1) = -known.at(0);
    }
    return anatomy_;
}

void EyeAnatomyTracker::reset()
{
    *this = {};
}
