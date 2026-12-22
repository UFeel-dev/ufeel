#ifndef UFEEL_MODEL_HANDTRACKINGRESULT_HPP
#define UFEEL_MODEL_HANDTRACKINGRESULT_HPP

#include "ufeel.h"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/Flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace ufeel
{

enum class HandTrackingStatus : std::uint8_t
{
    InternalError = UFEEL_HAND_TRACKING_STATUS_INTERNAL_ERROR,
    InvalidProcessor = UFEEL_HAND_TRACKING_STATUS_INVALID_PROCESSOR,
    UnsupportedFeature = UFEEL_HAND_TRACKING_STATUS_UNSUPPORTED_FEATURE,
    FrameUnavailable = UFEEL_HAND_TRACKING_STATUS_FRAME_UNAVAILABLE,
    HandUnavailable = UFEEL_HAND_TRACKING_STATUS_HAND_UNAVAILABLE,
    Valid = UFEEL_HAND_TRACKING_STATUS_VALID,
};

enum class Handedness : std::uint8_t
{
    Left = UFEEL_HANDEDNESS_LEFT,
    Right = UFEEL_HANDEDNESS_RIGHT,
};

enum class HandGesture : std::uint8_t
{
    None = UFEEL_HAND_GESTURE_NONE,
    Fist = UFEEL_HAND_GESTURE_FIST,
    OpenPalm = UFEEL_HAND_GESTURE_OPEN_PALM,
    PointingUp = UFEEL_HAND_GESTURE_POINTING_UP,
    ThumbDown = UFEEL_HAND_GESTURE_THUMB_DOWN,
    ThumbUp = UFEEL_HAND_GESTURE_THUMB_UP,
    Victory = UFEEL_HAND_GESTURE_VICTORY,
    ILoveYou = UFEEL_HAND_GESTURE_I_LOVE_YOU,
};

enum class HandSwipe : std::uint8_t
{
    None = UFEEL_HAND_SWIPE_NONE,
    Left = UFEEL_HAND_SWIPE_LEFT,
    Right = UFEEL_HAND_SWIPE_RIGHT,
    Up = UFEEL_HAND_SWIPE_UP,
    Down = UFEEL_HAND_SWIPE_DOWN,
};

enum class HandFingers : std::uint8_t
{
    None = 0U,
    Thumb = UFEEL_FINGER_THUMB,
    Index = UFEEL_FINGER_INDEX,
    Middle = UFEEL_FINGER_MIDDLE,
    Ring = UFEEL_FINGER_RING,
    Pinky = UFEEL_FINGER_PINKY,
};

template <> struct EnableFlags<HandFingers> : std::true_type
{
};

/** Edges are those of the mirrored view the player sees. */
enum class HandFeedback : std::uint8_t
{
    None = UFEEL_HAND_FEEDBACK_NONE,
    TooClose = UFEEL_HAND_FEEDBACK_TOO_CLOSE,
    TooFar = UFEEL_HAND_FEEDBACK_TOO_FAR,
    LeftEdge = UFEEL_HAND_FEEDBACK_LEFT_EDGE,
    RightEdge = UFEEL_HAND_FEEDBACK_RIGHT_EDGE,
    TopEdge = UFEEL_HAND_FEEDBACK_TOP_EDGE,
    BottomEdge = UFEEL_HAND_FEEDBACK_BOTTOM_EDGE,
};

template <> struct EnableFlags<HandFeedback> : std::true_type
{
};

struct HandPoint
{
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

inline constexpr std::size_t handLandmarkCount = UFEEL_HAND_LANDMARK_COUNT;

/** Landmark pairs of the hand skeleton. */
inline constexpr std::array<std::pair<std::size_t, std::size_t>, 21> handBones{{
    {0, 1},   {1, 2},   {2, 3},   {3, 4},   {0, 5},   {5, 6},   {6, 7},
    {7, 8},   {5, 9},   {9, 10},  {10, 11}, {11, 12}, {9, 13},  {13, 14},
    {14, 15}, {15, 16}, {13, 17}, {0, 17},  {17, 18}, {18, 19}, {19, 20},
}};

/** See UFeelHand in ufeel.h for the units of each field. */
struct Hand
{
    std::int32_t id = 0;
    Handedness handedness = Handedness::Right;
    float handednessScore = 0.0F;
    float presence = 0.0F;
    FaceBox box;
    std::array<HandPoint, handLandmarkCount> landmarks{};
    std::array<HandPoint, handLandmarkCount> worldLandmarks{};
    float pointerX = 0.5F;
    float pointerY = 0.5F;
    float velocityX = 0.0F;
    float velocityY = 0.0F;
    HandGesture gesture = HandGesture::None;
    float gestureScore = 0.0F;
    HandFingers extendedFingers = HandFingers::None;
    std::array<float, UFEEL_HAND_FINGER_COUNT> fingerCurl{};
    float pinchStrength = 0.0F;
    bool pinching = false;
    std::uint32_t pinchCount = 0;
    HandSwipe lastSwipe = HandSwipe::None;
    std::uint32_t swipeCount = 0;
    HandFeedback feedback = HandFeedback::None;
    float trackedSeconds = 0.0F;
};

struct HandTrackingResult
{
    HandTrackingStatus status = HandTrackingStatus::FrameUnavailable;
    std::vector<Hand> hands;

    [[nodiscard]] auto isValid() const -> bool
    {
        return status == HandTrackingStatus::Valid && !hands.empty();
    }

    [[nodiscard]] auto find(
        Handedness handedness
    ) const -> std::optional<Hand>
    {
        for (const auto& hand : hands)
        {
            if (hand.handedness == handedness)
            {
                return hand;
            }
        }
        return std::nullopt;
    }
};

} // namespace ufeel

#endif // UFEEL_MODEL_HANDTRACKINGRESULT_HPP
