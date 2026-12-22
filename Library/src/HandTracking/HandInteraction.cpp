#include "HandTracking/HandInteraction.hpp"

#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandGestureModel.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace
{

constexpr float PINCH_OPEN_DISTANCE = 0.85F;
constexpr float PINCH_CLOSED_DISTANCE = 0.3F;
constexpr float PINCH_START_DISTANCE = 0.35F;
constexpr float PINCH_RELEASE_DISTANCE = 0.5F;
constexpr float PINCH_RELEASE_SECONDS = 0.06F;
constexpr float PINCH_MAXIMUM_INDEX_CURL = 0.8F;
constexpr std::size_t INDEX_FINGER = 1;

constexpr float SWIPE_WINDOW_SECONDS = 0.5F;
constexpr float SWIPE_PALMS = 1.5F;
constexpr float SWIPE_PALMS_PER_SECOND = 6.5F;
constexpr float SWIPE_AXIS_RATIO = 1.3F;
constexpr float SWIPE_COOLDOWN_SECONDS = 0.4F;
constexpr float VELOCITY_SECONDS = 0.05F;

constexpr float GESTURE_MINIMUM_SCORE = 0.5F;
constexpr float GESTURE_HOLD_SECONDS = 0.1F;

constexpr float EDGE_MARGIN = 0.02F;
constexpr float TOO_CLOSE_PALM = 0.35F;
constexpr float TOO_FAR_PALM = 0.06F;

[[nodiscard]] auto mirrored(
    const ufeel::internal::HandPoints& image, cv::Size frameSize
) -> cv::Point2f
{
    auto const center = ufeel::internal::palmCenter(image);
    return {
        1.0F - (center.x / static_cast<float>(frameSize.width)),
        center.y / static_cast<float>(frameSize.height),
    };
}

[[nodiscard]] auto toPointer(
    cv::Point2f view, const HandPointerArea& area
) -> cv::Point2f
{
    return {
        area.width > 0.0F ? (view.x - area.x) / area.width : 0.5F,
        area.height > 0.0F ? (view.y - area.y) / area.height : 0.5F,
    };
}

} // namespace

void ufeel::internal::HandInteraction::update(
    const HandFrame& frame, const HandPointerArea& area, Hand& hand
)
{
    if (frame.frameSize.width <= 0 || frame.frameSize.height <= 0)
    {
        return;
    }

    float const seconds = std::max(frame.seconds, 0.0F);
    trackedSeconds_ += seconds;
    swipeCooldown_ = std::max(swipeCooldown_ - seconds, 0.0F);

    auto const position = toPointer(mirrored(frame.image, frame.frameSize), area);
    if (lastPosition_ && seconds > 0.0F)
    {
        auto const speed = (position - *lastPosition_) / seconds;
        velocity_ += (speed - velocity_) * (1.0F - std::exp(-seconds / VELOCITY_SECONDS));
    }
    lastPosition_ = position;

    auto const fingers = fingerState(frame.world);
    updatePinch(frame, fingers, hand);
    if (!pinching_)
    {
        auto const swipe = detectSwipe(frame.image);
        if (swipe != HandSwipe::None)
        {
            lastSwipe_ = swipe;
            ++swipeCount_;
        }
    }
    else
    {
        history_.clear();
    }
    updateGesture(frame.gestures, seconds, hand);

    hand.pointerX = std::clamp(position.x, 0.0F, 1.0F);
    hand.pointerY = std::clamp(position.y, 0.0F, 1.0F);
    hand.velocityX = velocity_.x;
    hand.velocityY = velocity_.y;
    hand.fingerCurl = fingers.curl;
    hand.extendedFingers = fingers.extended;
    hand.lastSwipe = lastSwipe_;
    hand.swipeCount = swipeCount_;
    hand.feedback = placementFeedback(frame.image, frame.frameSize);
    hand.trackedSeconds = trackedSeconds_;
}

auto ufeel::internal::HandInteraction::detectSwipe(
    const HandPoints& image
) -> HandSwipe
{
    auto const position = palmCenter(image);
    history_.push_back({.time = trackedSeconds_, .position = position, .scale = handScale(image)});
    while (history_.front().time < trackedSeconds_ - SWIPE_WINDOW_SECONDS)
    {
        history_.pop_front();
    }
    if (swipeCooldown_ > 0.0F)
    {
        return HandSwipe::None;
    }

    for (auto const& sample : history_)
    {
        // ! motion blur stretches the moving hand, its size is only right where the swipe started
        auto const travel = (position - sample.position) / std::max(sample.scale, 1.0F);
        float const needed =
            std::max(SWIPE_PALMS, SWIPE_PALMS_PER_SECOND * (trackedSeconds_ - sample.time));
        float const across = std::abs(travel.x);
        float const along = std::abs(travel.y);
        if (std::max(across, along) < needed ||
            std::max(across, along) < SWIPE_AXIS_RATIO * std::min(across, along))
        {
            continue;
        }

        swipeCooldown_ = SWIPE_COOLDOWN_SECONDS;
        history_.clear();
        if (across > along)
        {
            return travel.x > 0.0F ? HandSwipe::Left : HandSwipe::Right;
        }
        return travel.y < 0.0F ? HandSwipe::Up : HandSwipe::Down;
    }
    return HandSwipe::None;
}

void ufeel::internal::HandInteraction::updatePinch(
    const HandFrame& frame, const HandFingerState& fingers, Hand& hand
)
{
    // ! the depth of the world landmarks keeps touching fingertips apart, only the image ones meet
    float const distance = pinchDistance(frame.image);
    hand.pinchStrength = std::clamp(
        (PINCH_OPEN_DISTANCE - distance) / (PINCH_OPEN_DISTANCE - PINCH_CLOSED_DISTANCE), 0.0F, 1.0F
    );

    if (!pinching_ && distance < PINCH_START_DISTANCE &&
        fingers.curl.at(INDEX_FINGER) < PINCH_MAXIMUM_INDEX_CURL)
    {
        pinching_ = true;
        ++pinchCount_;
    }
    else if (pinching_ && distance > PINCH_RELEASE_DISTANCE)
    {
        pinching_ = distance < PINCH_OPEN_DISTANCE && pinchOpenSeconds_ < PINCH_RELEASE_SECONDS;
        pinchOpenSeconds_ += frame.seconds;
    }
    else
    {
        pinchOpenSeconds_ = 0.0F;
    }
    hand.pinching = pinching_;
    hand.pinchCount = pinchCount_;
}

void ufeel::internal::HandInteraction::updateGesture(
    const HandGestureScores& scores, float seconds, Hand& hand
)
{
    auto const best = static_cast<std::size_t>(std::ranges::max_element(scores) - scores.begin());
    auto const seen = scores.at(best) >= GESTURE_MINIMUM_SCORE ? static_cast<HandGesture>(best)
                                                               : HandGesture::None;

    if (seen != candidate_)
    {
        candidate_ = seen;
        candidateSeconds_ = 0.0F;
    }
    candidateSeconds_ += seconds;
    if (candidate_ != gesture_ && candidateSeconds_ >= GESTURE_HOLD_SECONDS)
    {
        gesture_ = candidate_;
    }

    hand.gesture = gesture_;
    hand.gestureScore = scores.at(static_cast<std::size_t>(gesture_));
}

auto ufeel::internal::placementFeedback(
    const HandPoints& image, cv::Size frameSize
) -> std::uint32_t
{
    if (frameSize.width <= 0 || frameSize.height <= 0)
    {
        return 0;
    }

    auto const width = static_cast<float>(frameSize.width);
    auto const height = static_cast<float>(frameSize.height);
    float left = std::numeric_limits<float>::max();
    float right = std::numeric_limits<float>::lowest();
    float top = std::numeric_limits<float>::max();
    float bottom = std::numeric_limits<float>::lowest();
    for (auto const& point : image)
    {
        float const x = 1.0F - (point.x / width);
        float const y = point.y / height;
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        bottom = std::max(bottom, y);
    }

    std::uint32_t feedback = 0;
    float const palm = palmLength(image) / height;
    if (palm > TOO_CLOSE_PALM)
    {
        feedback |= HandFeedbackTooClose;
    }
    else if (palm < TOO_FAR_PALM)
    {
        feedback |= HandFeedbackTooFar;
    }
    if (left < EDGE_MARGIN)
    {
        feedback |= HandFeedbackLeftEdge;
    }
    if (right > 1.0F - EDGE_MARGIN)
    {
        feedback |= HandFeedbackRightEdge;
    }
    if (top < EDGE_MARGIN)
    {
        feedback |= HandFeedbackTopEdge;
    }
    if (bottom > 1.0F - EDGE_MARGIN)
    {
        feedback |= HandFeedbackBottomEdge;
    }
    return feedback;
}
