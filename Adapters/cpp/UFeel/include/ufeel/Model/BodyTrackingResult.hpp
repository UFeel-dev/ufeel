#ifndef UFEEL_MODEL_BODYTRACKINGRESULT_HPP
#define UFEEL_MODEL_BODYTRACKINGRESULT_HPP

#include "ufeel.h"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/Flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace ufeel
{

enum class BodyTrackingStatus : std::uint8_t
{
    InternalError = UFEEL_BODY_TRACKING_STATUS_INTERNAL_ERROR,
    InvalidProcessor = UFEEL_BODY_TRACKING_STATUS_INVALID_PROCESSOR,
    UnsupportedFeature = UFEEL_BODY_TRACKING_STATUS_UNSUPPORTED_FEATURE,
    FrameUnavailable = UFEEL_BODY_TRACKING_STATUS_FRAME_UNAVAILABLE,
    BodyUnavailable = UFEEL_BODY_TRACKING_STATUS_BODY_UNAVAILABLE,
    Valid = UFEEL_BODY_TRACKING_STATUS_VALID,
};

/** Edges are those of the mirrored view the player sees. */
enum class BodyFeedback : std::uint8_t
{
    None = UFEEL_BODY_FEEDBACK_NONE,
    TooClose = UFEEL_BODY_FEEDBACK_TOO_CLOSE,
    TooFar = UFEEL_BODY_FEEDBACK_TOO_FAR,
    LeftEdge = UFEEL_BODY_FEEDBACK_LEFT_EDGE,
    RightEdge = UFEEL_BODY_FEEDBACK_RIGHT_EDGE,
    TopEdge = UFEEL_BODY_FEEDBACK_TOP_EDGE,
    BottomEdge = UFEEL_BODY_FEEDBACK_BOTTOM_EDGE,
};

template <> struct EnableFlags<BodyFeedback> : std::true_type
{
};

struct BodyPoint
{
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    float visibility = 0.0F;
};

inline constexpr std::size_t bodyLandmarkCount = UFEEL_BODY_LANDMARK_COUNT;

/** Landmark pairs of the body skeleton. */
inline constexpr std::array<std::pair<std::size_t, std::size_t>, 12> bodyBones{{
    {11, 12},
    {11, 13},
    {13, 15},
    {12, 14},
    {14, 16},
    {11, 23},
    {12, 24},
    {23, 24},
    {23, 25},
    {25, 27},
    {24, 26},
    {26, 28},
}};

/** See UFeelBodyArm in ufeel.h for the angles. */
struct BodyArm
{
    float angle = 0.0F;
    float bend = 0.0F;
    float visibility = 0.0F;
};

/** See UFeelBody in ufeel.h for the units of each field. */
struct Body
{
    float presence = 0.0F;
    FaceBox box;
    std::array<BodyPoint, bodyLandmarkCount> landmarks{};
    std::array<BodyPoint, bodyLandmarkCount> worldLandmarks{};
    float positionX = 0.5F;
    float positionY = 0.5F;
    float lean = 0.0F;
    BodyArm leftArm;
    BodyArm rightArm;
    BodyFeedback feedback = BodyFeedback::None;
    float trackedSeconds = 0.0F;
};

struct BodyTrackingResult
{
    BodyTrackingStatus status = BodyTrackingStatus::FrameUnavailable;
    Body body;

    [[nodiscard]] auto isValid() const -> bool
    {
        return status == BodyTrackingStatus::Valid;
    }
};

} // namespace ufeel

#endif // UFEEL_MODEL_BODYTRACKINGRESULT_HPP
