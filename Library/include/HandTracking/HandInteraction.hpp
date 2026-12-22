#ifndef HANDTRACKING_HANDINTERACTION_HPP
#define HANDTRACKING_HANDINTERACTION_HPP

#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandGestureModel.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <cstdint>
#include <deque>
#include <optional>

namespace ufeel::internal
{

struct HandFrame
{
    HandPoints image{};
    HandPoints world{};
    cv::Size frameSize;
    HandGestureScores gestures{};
    float seconds = 0.0F;
};

class HandInteraction
{
public:

    void update(const HandFrame& frame, const HandPointerArea& area, Hand& hand);

private:

    struct Sample
    {
        float time;
        cv::Point2f position;
        float scale;
    };

    [[nodiscard]] auto detectSwipe(const HandPoints& image) -> HandSwipe;
    void updatePinch(const HandFrame& frame, const HandFingerState& fingers, Hand& hand);
    void updateGesture(const HandGestureScores& scores, float seconds, Hand& hand);

    float trackedSeconds_ = 0.0F;
    std::optional<cv::Point2f> lastPosition_;
    cv::Point2f velocity_;
    std::deque<Sample> history_;
    float swipeCooldown_ = 0.0F;
    HandSwipe lastSwipe_ = HandSwipe::None;
    std::uint32_t swipeCount_ = 0;
    bool pinching_ = false;
    float pinchOpenSeconds_ = 0.0F;
    std::uint32_t pinchCount_ = 0;
    HandGesture gesture_ = HandGesture::None;
    HandGesture candidate_ = HandGesture::None;
    float candidateSeconds_ = 0.0F;
};

[[nodiscard]] auto placementFeedback(const HandPoints& image, cv::Size frameSize) -> std::uint32_t;

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDINTERACTION_HPP
