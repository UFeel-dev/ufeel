#include "BodyTracking/BodyTrackingResult.hpp"
#include "DataProcessor.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/FrameConversion.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "opencv2/core/mat.hpp"
#include "ufeel.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <new>

using ufeel::internal::convertFrame;
using ufeel::internal::FrameCopyPolicy;
using ufeel::internal::guarded;
using ufeel::internal::guardedVoid;
using ufeel::internal::ProcessorBackend;
using ufeel::internal::toUFeelStatus;

namespace
{

auto toUFeelBodyTrackingStatus(
    BodyTrackingStatus status
) -> int32_t
{
    switch (status)
    {
    case BodyTrackingStatus::BodyUnavailable:
        return UFEEL_BODY_TRACKING_STATUS_BODY_UNAVAILABLE;
    case BodyTrackingStatus::Valid:
        return UFEEL_BODY_TRACKING_STATUS_VALID;
    case BodyTrackingStatus::FrameUnavailable:
        return UFEEL_BODY_TRACKING_STATUS_FRAME_UNAVAILABLE;
    }
    return UFEEL_BODY_TRACKING_STATUS_INTERNAL_ERROR;
}

auto toUFeelBodyPoint(
    const BodyPoint& point
) -> UFeelBodyPoint
{
    return {.x = point.x, .y = point.y, .z = point.z, .visibility = point.visibility};
}

auto toUFeelBodyArm(
    const BodyArm& arm
) -> UFeelBodyArm
{
    return {.angle = arm.angle, .bend = arm.bend, .visibility = arm.visibility};
}

void copyBody(
    const Body& body, UFeelBody& out
)
{
    out.presence = body.presence;
    out.box = {
        .x = body.box.x, .y = body.box.y, .width = body.box.width, .height = body.box.height};
    std::ranges::transform(body.landmarks, std::begin(out.landmarks), toUFeelBodyPoint);
    std::ranges::transform(body.worldLandmarks, std::begin(out.worldLandmarks), toUFeelBodyPoint);
    out.positionX = body.positionX;
    out.positionY = body.positionY;
    out.lean = body.lean;
    out.leftArm = toUFeelBodyArm(body.leftArm);
    out.rightArm = toUFeelBodyArm(body.rightArm);
    out.feedback = static_cast<int32_t>(body.feedback);
    out.trackedSeconds = body.trackedSeconds;
}

auto bodyTrackingOutcome(
    ProcessorBackend& backend, DataProcessorStatus updateStatus
) -> int32_t
{
    if (updateStatus != DataProcessorStatus::Ok)
    {
        return toUFeelStatus(updateStatus);
    }
    return backend.getBodyTracking().status == BodyTrackingStatus::Valid
               ? UFEEL_STATUS_OK
               : UFEEL_STATUS_NO_BODY_TRACKING;
}

} // namespace

extern "C" {

auto ufeel_update_body_tracking(
    UFeelProcessor* processor
) -> int32_t
{
    return guarded(
        "ufeel_update_body_tracking", int32_t{UFEEL_STATUS_INTERNAL_ERROR}, [processor] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            auto& backend = *processor->processor;
            return bodyTrackingOutcome(backend, backend.updateBodyTracking());
        }
    );
}

auto ufeel_update_body_tracking_from_frame(
    UFeelProcessor* processor, const UFeelFrame* frame
) -> int32_t
{
    return guarded(
        "ufeel_update_body_tracking_from_frame",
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
            return bodyTrackingOutcome(
                backend, backend.updateBodyTrackingFromFrame(frameConverted)
            );
        }
    );
}

auto ufeel_get_body_tracking_result(
    UFeelProcessor* processor, UFeelBodyTrackingResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_body_tracking_result",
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
            if (!processor->processor->isSupported(BodyTracking))
            {
                result->status = UFEEL_BODY_TRACKING_STATUS_UNSUPPORTED_FEATURE;
                return UFEEL_STATUS_UNSUPPORTED_FEATURE;
            }

            const auto bodyTracking = processor->processor->getBodyTracking();
            result->status = toUFeelBodyTrackingStatus(bodyTracking.status);
            if (bodyTracking.status != BodyTrackingStatus::Valid)
            {
                return UFEEL_STATUS_NO_BODY_TRACKING;
            }
            copyBody(bodyTracking.body, result->body);
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_create_body_tracking_result() -> UFeelBodyTrackingResult*
{
    return guarded(
        "ufeel_create_body_tracking_result",
        static_cast<UFeelBodyTrackingResult*>(nullptr),
        [] -> UFeelBodyTrackingResult* { return new UFeelBodyTrackingResult{}; }
    );
}

void ufeel_free_body_tracking_result(
    UFeelBodyTrackingResult* result
)
{
    guardedVoid("ufeel_free_body_tracking_result", [result] -> void { delete result; });
}
}
