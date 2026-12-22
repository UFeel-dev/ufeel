#ifndef BODYTRACKING_BODYTRACKINGRESULT_HPP
#define BODYTRACKING_BODYTRACKINGRESULT_HPP

#include <array>
#include <cstddef>
#include <cstdint>

constexpr std::size_t BODY_LANDMARK_COUNT = 33;

enum class BodyTrackingStatus : std::uint8_t
{
    BodyUnavailable,
    Valid,
    FrameUnavailable,
};

enum BodyFeedbackFlags : std::uint8_t // NOLINT(cppcoreguidelines-use-enum-class): bit flags
                                      // mirrored by the public C API.
{
    BodyFeedbackTooClose = 1U << 0U,
    BodyFeedbackTooFar = 1U << 1U,
    BodyFeedbackLeftEdge = 1U << 2U,
    BodyFeedbackRightEdge = 1U << 3U,
    BodyFeedbackTopEdge = 1U << 4U,
    BodyFeedbackBottomEdge = 1U << 5U,
};

struct BodyPoint
{
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float visibility = 0.0F;
};

struct BodyBox
{
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;
};

struct BodyArm
{
    float angle = 0.0F;
    float bend = 0.0F;
    float visibility = 0.0F;
};

struct Body
{
    float presence = 0.0F;
    BodyBox box;
    std::array<BodyPoint, BODY_LANDMARK_COUNT> landmarks{};
    std::array<BodyPoint, BODY_LANDMARK_COUNT> worldLandmarks{};
    float positionX = 0.5F;
    float positionY = 0.5F;
    float lean = 0.0F;
    BodyArm leftArm;
    BodyArm rightArm;
    std::uint32_t feedback = 0;
    float trackedSeconds = 0.0F;
};

struct BodyTrackingResult
{
    BodyTrackingStatus status = BodyTrackingStatus::BodyUnavailable;
    Body body;
};

#endif // BODYTRACKING_BODYTRACKINGRESULT_HPP
