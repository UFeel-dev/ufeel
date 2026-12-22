#ifndef HANDTRACKING_HANDTRACKINGRESULT_HPP
#define HANDTRACKING_HANDTRACKINGRESULT_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

constexpr std::size_t HAND_LANDMARK_COUNT = 21;
constexpr std::size_t HAND_FINGER_COUNT = 5;
constexpr std::size_t HAND_MAX_COUNT = 2;

enum class HandTrackingStatus : std::uint8_t
{
    HandUnavailable,
    Valid,
    FrameUnavailable,
};

enum class Handedness : std::uint8_t
{
    Left,
    Right,
};

enum class HandGesture : std::uint8_t
{
    None,
    Fist,
    OpenPalm,
    PointingUp,
    ThumbDown,
    ThumbUp,
    Victory,
    ILoveYou,
};

enum class HandSwipe : std::uint8_t
{
    None,
    Left,
    Right,
    Up,
    Down,
};

enum HandFeedbackFlags : std::uint8_t // NOLINT(cppcoreguidelines-use-enum-class): bit flags
                                      // mirrored by the public C API.
{
    HandFeedbackTooClose = 1U << 0U,
    HandFeedbackTooFar = 1U << 1U,
    HandFeedbackLeftEdge = 1U << 2U,
    HandFeedbackRightEdge = 1U << 3U,
    HandFeedbackTopEdge = 1U << 4U,
    HandFeedbackBottomEdge = 1U << 5U,
};

enum HandFingerFlags : std::uint8_t // NOLINT(cppcoreguidelines-use-enum-class): bit flags mirrored
                                    // by the public C API.
{
    HandFingerThumb = 1U << 0U,
    HandFingerIndex = 1U << 1U,
    HandFingerMiddle = 1U << 2U,
    HandFingerRing = 1U << 3U,
    HandFingerPinky = 1U << 4U,
};

struct HandPoint
{
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
};

struct HandBox
{
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;
};

struct HandPointerArea
{
    float x = 0.15F;
    float y = 0.1F;
    float width = 0.7F;
    float height = 0.6F;
};

struct Hand
{
    std::int32_t id = 0;
    Handedness handedness = Handedness::Right;
    float handednessScore = 0.0F;
    float presence = 0.0F;
    HandBox box;
    std::array<HandPoint, HAND_LANDMARK_COUNT> landmarks{};
    std::array<HandPoint, HAND_LANDMARK_COUNT> worldLandmarks{};
    float pointerX = 0.5F;
    float pointerY = 0.5F;
    float velocityX = 0.0F;
    float velocityY = 0.0F;
    HandGesture gesture = HandGesture::None;
    float gestureScore = 0.0F;
    std::uint32_t extendedFingers = 0;
    std::array<float, HAND_FINGER_COUNT> fingerCurl{};
    float pinchStrength = 0.0F;
    bool pinching = false;
    std::uint32_t pinchCount = 0;
    HandSwipe lastSwipe = HandSwipe::None;
    std::uint32_t swipeCount = 0;
    std::uint32_t feedback = 0;
    float trackedSeconds = 0.0F;
};

struct HandTrackingResult
{
    HandTrackingStatus status = HandTrackingStatus::HandUnavailable;
    std::vector<Hand> hands;
};

#endif // HANDTRACKING_HANDTRACKINGRESULT_HPP
