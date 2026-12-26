#include "BodyTracking/BodyPose.hpp"

#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>

namespace
{

namespace body = ufeel::internal::body;
using ufeel::internal::BodyObservation;
using ufeel::internal::VISIBLE;

constexpr float DEGREES = 180.0F / std::numbers::pi_v<float>;
constexpr float SHORTEST_ARM = 0.4F;
constexpr float CLOSE_SHOULDERS = 0.6F;
constexpr float FAR_SHOULDERS = 0.06F;
constexpr float EDGE = 0.03F;

[[nodiscard]] auto imagePoint(
    const BodyObservation& observation, std::size_t index
) -> cv::Point2f
{
    auto const& point = observation.image.at(index);
    return {point.x, point.y};
}

[[nodiscard]] auto shoulderWidth(
    const BodyObservation& observation
) -> float
{
    return static_cast<float>(cv::norm(
        imagePoint(observation, body::LEFT_SHOULDER) - imagePoint(observation, body::RIGHT_SHOULDER)
    ));
}

[[nodiscard]] auto bendDegrees(
    const cv::Point3f& shoulder, const cv::Point3f& elbow, const cv::Point3f& wrist
) -> float
{
    auto const upper = elbow - shoulder;
    auto const lower = wrist - elbow;
    auto const lengths = static_cast<float>(cv::norm(upper) * cv::norm(lower));
    if (lengths <= 0.0F)
    {
        return 0.0F;
    }
    return std::acos(std::clamp(upper.dot(lower) / lengths, -1.0F, 1.0F)) * DEGREES;
}

[[nodiscard]] auto describeArm(
    const BodyObservation& observation,
    std::size_t shoulderIndex,
    std::size_t elbowIndex,
    std::size_t wristIndex,
    float outward
) -> BodyArm
{
    auto const shoulder = imagePoint(observation, shoulderIndex);
    auto const wrist = imagePoint(observation, wristIndex) - shoulder;
    float const wristVisibility = observation.visibility.at(wristIndex);
    // ! an arm pointing at the camera puts the wrist on the shoulder, where its direction is noise
    bool const useWrist =
        wristVisibility >= VISIBLE && cv::norm(wrist) >= SHORTEST_ARM * shoulderWidth(observation);
    auto const reach = useWrist ? wrist : imagePoint(observation, elbowIndex) - shoulder;
    float const angle = std::atan2(reach.x * outward, reach.y) * DEGREES;

    return {
        .angle = angle < -90.0F ? angle + 360.0F : angle,
        .bend = bendDegrees(
            observation.world.at(shoulderIndex),
            observation.world.at(elbowIndex),
            observation.world.at(wristIndex)
        ),
        .visibility = useWrist ? wristVisibility : observation.visibility.at(elbowIndex),
    };
}

[[nodiscard]] auto visibleBox(
    const BodyObservation& observation, cv::Size frameSize
) -> BodyBox
{
    cv::Point2f minimum(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
    cv::Point2f maximum(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
    for (std::size_t index = 0; index < BODY_LANDMARK_COUNT; ++index)
    {
        if (observation.visibility.at(index) >= VISIBLE)
        {
            auto const point = imagePoint(observation, index);
            minimum = {std::min(minimum.x, point.x), std::min(minimum.y, point.y)};
            maximum = {std::max(maximum.x, point.x), std::max(maximum.y, point.y)};
        }
    }
    if (maximum.x < minimum.x)
    {
        return {};
    }
    auto const width = static_cast<float>(frameSize.width);
    auto const height = static_cast<float>(frameSize.height);
    return {
        .x = minimum.x / width,
        .y = minimum.y / height,
        .width = (maximum.x - minimum.x) / width,
        .height = (maximum.y - minimum.y) / height,
    };
}

[[nodiscard]] auto feedbackFor(
    const Body& result, float shoulders
) -> std::uint32_t
{
    auto const& left = result.landmarks.at(body::LEFT_SHOULDER);
    auto const& right = result.landmarks.at(body::RIGHT_SHOULDER);
    std::uint32_t feedback = 0;
    if (shoulders > CLOSE_SHOULDERS)
    {
        feedback |= BodyFeedbackTooClose;
    }
    else if (shoulders < FAR_SHOULDERS)
    {
        feedback |= BodyFeedbackTooFar;
    }
    if (std::max(left.x, right.x) > 1.0F - EDGE)
    {
        feedback |= BodyFeedbackLeftEdge;
    }
    if (std::min(left.x, right.x) < EDGE)
    {
        feedback |= BodyFeedbackRightEdge;
    }
    if (result.landmarks.at(body::NOSE).y < EDGE)
    {
        feedback |= BodyFeedbackTopEdge;
    }
    if (std::max(left.y, right.y) > 1.0F - EDGE)
    {
        feedback |= BodyFeedbackBottomEdge;
    }
    return feedback;
}

} // namespace

auto ufeel::internal::describeBody(
    const BodyObservation& observation, cv::Size frameSize
) -> Body
{
    auto const width = static_cast<float>(frameSize.width);
    auto const height = static_cast<float>(frameSize.height);

    Body result;
    result.presence = observation.presence;
    for (std::size_t index = 0; index < BODY_LANDMARK_COUNT; ++index)
    {
        auto const& point = observation.image.at(index);
        auto const& world = observation.world.at(index);
        float const visibility = observation.visibility.at(index);
        result.landmarks.at(index) = {
            .x = point.x / width,
            .y = point.y / height,
            .z = point.z / width,
            .visibility = visibility,
        };
        result.worldLandmarks.at(index) = {
            .x = world.x, .y = world.y, .z = world.z, .visibility = visibility};
    }
    result.box = visibleBox(observation, frameSize);

    auto const left = imagePoint(observation, body::LEFT_SHOULDER);
    auto const right = imagePoint(observation, body::RIGHT_SHOULDER);
    result.positionX = std::clamp(1.0F - ((left.x + right.x) * 0.5F / width), 0.0F, 1.0F);
    result.positionY = std::clamp((left.y + right.y) * 0.5F / height, 0.0F, 1.0F);
    result.lean = std::atan2(right.y - left.y, left.x - right.x) * DEGREES;
    result.leftArm =
        describeArm(observation, body::LEFT_SHOULDER, body::LEFT_ELBOW, body::LEFT_WRIST, 1.0F);
    result.rightArm =
        describeArm(observation, body::RIGHT_SHOULDER, body::RIGHT_ELBOW, body::RIGHT_WRIST, -1.0F);
    result.feedback = feedbackFor(result, shoulderWidth(observation) / width);
    return result;
}
