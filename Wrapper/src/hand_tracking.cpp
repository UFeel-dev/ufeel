#include "DataProcessor.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/FrameConversion.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "opencv2/core/mat.hpp"
#include "ufeel.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <new>

using ufeel::internal::convertFrame;
using ufeel::internal::FrameCopyPolicy;
using ufeel::internal::guarded;
using ufeel::internal::guardedFeature;
using ufeel::internal::guardedVoid;
using ufeel::internal::ProcessorBackend;
using ufeel::internal::toUFeelStatus;

namespace
{

auto toUFeelHandTrackingStatus(
    HandTrackingStatus status
) -> int32_t
{
    switch (status)
    {
    case HandTrackingStatus::HandUnavailable:
        return UFEEL_HAND_TRACKING_STATUS_HAND_UNAVAILABLE;
    case HandTrackingStatus::Valid:
        return UFEEL_HAND_TRACKING_STATUS_VALID;
    case HandTrackingStatus::FrameUnavailable:
        return UFEEL_HAND_TRACKING_STATUS_FRAME_UNAVAILABLE;
    }
    return UFEEL_HAND_TRACKING_STATUS_INTERNAL_ERROR;
}

auto toUFeelHandedness(
    Handedness handedness
) -> int32_t
{
    return handedness == Handedness::Left ? UFEEL_HANDEDNESS_LEFT : UFEEL_HANDEDNESS_RIGHT;
}

auto toUFeelPoint(
    const HandPoint& point
) -> UFeelPoint3
{
    return {.x = point.x, .y = point.y, .z = point.z};
}

void copyHand(
    const Hand& hand, UFeelHand& out
)
{
    out.id = hand.id;
    out.handedness = toUFeelHandedness(hand.handedness);
    out.handednessScore = hand.handednessScore;
    out.presence = hand.presence;
    out.box = {
        .x = hand.box.x, .y = hand.box.y, .width = hand.box.width, .height = hand.box.height};
    std::ranges::transform(hand.landmarks, std::begin(out.landmarks), toUFeelPoint);
    std::ranges::transform(hand.worldLandmarks, std::begin(out.worldLandmarks), toUFeelPoint);
    out.pointerX = hand.pointerX;
    out.pointerY = hand.pointerY;
    out.velocityX = hand.velocityX;
    out.velocityY = hand.velocityY;
    out.gesture = static_cast<int32_t>(hand.gesture);
    out.gestureScore = hand.gestureScore;
    out.extendedFingers = static_cast<int32_t>(hand.extendedFingers);
    std::ranges::copy(hand.fingerCurl, std::begin(out.fingerCurl));
    out.pinchStrength = hand.pinchStrength;
    out.isPinching = hand.pinching ? 1 : 0;
    out.pinchCount = hand.pinchCount;
    out.lastSwipe = static_cast<int32_t>(hand.lastSwipe);
    out.swipeCount = hand.swipeCount;
    out.feedback = static_cast<int32_t>(hand.feedback);
    out.trackedSeconds = hand.trackedSeconds;
}

void copyResult(
    const HandTrackingResult& handTracking, UFeelHandTrackingResult& result
)
{
    result.status = toUFeelHandTrackingStatus(handTracking.status);
    const auto count = std::min(handTracking.hands.size(), std::size_t{UFEEL_HAND_MAX_COUNT});
    result.count = static_cast<int32_t>(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        copyHand(handTracking.hands.at(index), result.hands[index]);
    }
}

auto handTrackingOutcome(
    ProcessorBackend& backend, DataProcessorStatus updateStatus
) -> int32_t
{
    if (updateStatus != DataProcessorStatus::Ok)
    {
        return toUFeelStatus(updateStatus);
    }
    return backend.getHandTracking().status == HandTrackingStatus::Valid
               ? UFEEL_STATUS_OK
               : UFEEL_STATUS_NO_HAND_TRACKING;
}

} // namespace

extern "C" {

auto ufeel_update_hand_tracking(
    UFeelProcessor* processor
) -> int32_t
{
    return guarded(
        "ufeel_update_hand_tracking", int32_t{UFEEL_STATUS_INTERNAL_ERROR}, [processor] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            auto& backend = *processor->processor;
            return handTrackingOutcome(backend, backend.updateHandTracking());
        }
    );
}

auto ufeel_update_hand_tracking_from_frame(
    UFeelProcessor* processor, const UFeelFrame* frame
) -> int32_t
{
    return guarded(
        "ufeel_update_hand_tracking_from_frame",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, frame] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            const cv::Mat frameConverted = convertFrame(frame, FrameCopyPolicy::Borrow);
            if (frameConverted.empty())
            {
                return UFEEL_STATUS_INVALID_FRAME;
            }
            auto& backend = *processor->processor;
            return handTrackingOutcome(
                backend, backend.updateHandTrackingFromFrame(frameConverted)
            );
        }
    );
}

auto ufeel_get_hand_tracking_result(
    UFeelProcessor* processor, UFeelHandTrackingResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_hand_tracking_result",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, result] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            if (result == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }

            *result = {};
            if (!processor->processor->isSupported(HandTracking))
            {
                result->status = UFEEL_HAND_TRACKING_STATUS_UNSUPPORTED_FEATURE;
                return UFEEL_STATUS_UNSUPPORTED_FEATURE;
            }

            const auto handTracking = processor->processor->getHandTracking();
            copyResult(handTracking, *result);
            return handTracking.status == HandTrackingStatus::Valid ? UFEEL_STATUS_OK
                                                                    : UFEEL_STATUS_NO_HAND_TRACKING;
        }
    );
}

auto ufeel_set_hand_tracking_max_hands(
    UFeelProcessor* processor, int32_t count
) -> int32_t
{
    return guardedFeature<HandTracking>(
        "ufeel_set_hand_tracking_max_hands",
        processor,
        count >= 1 && count <= UFEEL_HAND_MAX_COUNT,
        [count](ProcessorBackend& backend) -> int32_t {
            return toUFeelStatus(backend.setHandTrackingMaxHands(count));
        }
    );
}

auto ufeel_set_hand_tracking_pointer_area(
    UFeelProcessor* processor, UFeelRect area
) -> int32_t
{
    return guardedFeature<HandTracking>(
        "ufeel_set_hand_tracking_pointer_area",
        processor,
        [area](ProcessorBackend& backend) -> int32_t {
            return toUFeelStatus(backend.setHandTrackingPointerArea(
                {.x = area.x, .y = area.y, .width = area.width, .height = area.height}
            ));
        }
    );
}

auto ufeel_create_hand_tracking_result() -> UFeelHandTrackingResult*
{
    return guarded(
        "ufeel_create_hand_tracking_result",
        static_cast<UFeelHandTrackingResult*>(nullptr),
        [] -> UFeelHandTrackingResult* { return new UFeelHandTrackingResult{}; }
    );
}

void ufeel_free_hand_tracking_result(
    UFeelHandTrackingResult* result
)
{
    guardedVoid("ufeel_free_hand_tracking_result", [result] -> void { delete result; });
}
}
