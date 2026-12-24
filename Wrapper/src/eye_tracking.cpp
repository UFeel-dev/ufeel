#include "DataProcessor.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/FrameConversion.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "ufeel.h"

#include <cmath>
#include <cstdint>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>

using ufeel::internal::convertFrame;
using ufeel::internal::FrameCopyPolicy;
using ufeel::internal::guarded;
using ufeel::internal::guardedFeature;
using ufeel::internal::guardedVoid;
using ufeel::internal::isNonEmpty;
using ufeel::internal::ProcessorBackend;
using ufeel::internal::toUFeelStatus;

namespace
{

auto toUFeelEyeTrackingStatus(
    EyeTrackingStatus status
) -> int32_t
{
    switch (status)
    {
    case EyeTrackingStatus::NotCalibrated:
        return UFEEL_EYE_TRACKING_STATUS_NOT_CALIBRATED;
    case EyeTrackingStatus::FaceUnavailable:
        return UFEEL_EYE_TRACKING_STATUS_FACE_UNAVAILABLE;
    case EyeTrackingStatus::LowQuality:
        return UFEEL_EYE_TRACKING_STATUS_LOW_QUALITY;
    case EyeTrackingStatus::Calibrating:
        return UFEEL_EYE_TRACKING_STATUS_CALIBRATING;
    case EyeTrackingStatus::Valid:
        return UFEEL_EYE_TRACKING_STATUS_VALID;
    case EyeTrackingStatus::Disabled:
        return UFEEL_EYE_TRACKING_STATUS_DISABLED;
    case EyeTrackingStatus::FrameUnavailable:
        return UFEEL_EYE_TRACKING_STATUS_FRAME_UNAVAILABLE;
    }
    return UFEEL_EYE_TRACKING_STATUS_INTERNAL_ERROR;
}

void copyResult(
    const EyeTrackingResult& source, UFeelEyeTrackingResult& target
)
{
    target.status = toUFeelEyeTrackingStatus(source.status);
    target.x = source.x;
    target.y = source.y;
    target.recordedX = source.recordedX;
    target.recordedY = source.recordedY;
    target.confidence = source.confidence;
    target.directions = static_cast<int32_t>(source.directions);
    target.gazeX = source.gazeX;
    target.gazeY = source.gazeY;
    target.leftOpenness = source.leftOpenness;
    target.rightOpenness = source.rightOpenness;
    target.eyeState = static_cast<int32_t>(source.eyeState);
    target.blinkCount = source.blinkCount;
    target.eyesClosedSeconds = source.eyesClosedSeconds;
}

} // namespace

extern "C" {

auto ufeel_update_eye_tracking(
    UFeelProcessor* processor
) -> int32_t
{
    return guarded(
        "ufeel_update_eye_tracking", int32_t{UFEEL_STATUS_INTERNAL_ERROR}, [processor] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            const auto updateStatus = processor->processor->updateEyeTracking();
            if (updateStatus != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(updateStatus);
            }

            return processor->processor->getEyeTracking().status == EyeTrackingStatus::Valid
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_NO_EYE_TRACKING;
        }
    );
}

auto ufeel_update_eye_tracking_from_frame(
    UFeelProcessor* processor, const UFeelFrame* frame
) -> int32_t
{
    return guarded(
        "ufeel_update_eye_tracking_from_frame",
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

            const auto updateStatus =
                processor->processor->updateEyeTrackingFromFrame(frameConverted);
            if (updateStatus != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(updateStatus);
            }

            return processor->processor->getEyeTracking().status == EyeTrackingStatus::Valid
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_NO_EYE_TRACKING;
        }
    );
}

auto ufeel_begin_eye_tracking_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_begin_eye_tracking_calibration",
        processor,
        [](ProcessorBackend& backend) -> int32_t {
            backend.beginEyeTrackingCalibration();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_set_eye_tracking_calibration_target(
    UFeelProcessor* processor, float screenX, float screenY
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_set_eye_tracking_calibration_target",
        processor,
        std::isfinite(screenX) && std::isfinite(screenY),
        [screenX, screenY](ProcessorBackend& backend) -> int32_t {
            return backend.setEyeTrackingCalibrationTarget(screenX, screenY)
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_INVALID_STATE;
        }
    );
}

auto ufeel_finish_eye_tracking_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_finish_eye_tracking_calibration",
        processor,
        [](ProcessorBackend& backend) -> int32_t {
            return backend.finishEyeTrackingCalibration()
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_EYE_TRACKING_CALIBRATION_FAILED;
        }
    );
}

auto ufeel_cancel_eye_tracking_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_cancel_eye_tracking_calibration",
        processor,
        [](ProcessorBackend& backend) -> int32_t {
            backend.cancelEyeTrackingCalibration();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_clear_eye_tracking_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_clear_eye_tracking_calibration",
        processor,
        [](ProcessorBackend& backend) -> int32_t {
            backend.clearEyeTrackingCalibration();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_set_eye_tracking_head_weight(
    UFeelProcessor* processor, float weight
) -> int32_t
{
    return guarded(
        "ufeel_set_eye_tracking_head_weight",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, weight] -> UFeelStatus {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            if (!std::isfinite(weight) || weight < 0.0F || weight > 1.0F)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }
            processor->processor->setEyeTrackingHeadWeight(weight);
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_correct_eye_tracking_drift(
    UFeelProcessor* processor, float screenX, float screenY
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_correct_eye_tracking_drift",
        processor,
        std::isfinite(screenX) && std::isfinite(screenY) && screenX >= 0.0F && screenX <= 1.0F &&
            screenY >= 0.0F && screenY <= 1.0F,
        [screenX, screenY](ProcessorBackend& backend) -> int32_t {
            return backend.correctEyeTrackingDrift(screenX, screenY) ? UFEEL_STATUS_OK
                                                                     : UFEEL_STATUS_INVALID_STATE;
        }
    );
}

auto ufeel_reset_eye_tracking_drift_correction(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_reset_eye_tracking_drift_correction",
        processor,
        [](ProcessorBackend& backend) -> int32_t {
            backend.resetEyeTrackingDriftCorrection();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_get_eye_tracking_result(
    UFeelProcessor* processor, UFeelEyeTrackingResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_eye_tracking_result",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, result] -> UFeelStatus {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            if (result == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }

            *result = {};
            if (!processor->processor->isSupported(EyeTracking))
            {
                result->status = UFEEL_EYE_TRACKING_STATUS_UNSUPPORTED_FEATURE;
                return UFEEL_STATUS_NO_EYE_TRACKING;
            }

            const auto eyeTracking = processor->processor->getEyeTracking();
            copyResult(eyeTracking, *result);

            return eyeTracking.status == EyeTrackingStatus::Valid ? UFEEL_STATUS_OK
                                                                  : UFEEL_STATUS_NO_EYE_TRACKING;
        }
    );
}

void ufeel_get_eye_tracking_result_from_frame(
    UFeelProcessor* processor,
    const UFeelFrame* frame,
    void (*handler)(UFeelEyeTrackingResult* eyeTracking)
)
{
    guardedVoid("ufeel_get_eye_tracking_result_from_frame", [processor, frame, handler] -> void {
        if (handler == nullptr)
        {
            throw std::invalid_argument("eye-tracking result handler must not be null");
        }

        auto result = std::make_unique<UFeelEyeTrackingResult>();

        *result = {};

        if (processor == nullptr)
        {
            result->status = UFEEL_EYE_TRACKING_STATUS_INVALID_PROCESSOR;
            handler(result.get());
            return;
        }

        const cv::Mat frameConverted = convertFrame(frame, FrameCopyPolicy::Borrow);

        if (frameConverted.empty())
        {
            result->status = UFEEL_EYE_TRACKING_STATUS_FRAME_UNAVAILABLE;
            handler(result.get());
            return;
        }

        copyResult(processor->processor->getEyeTrackingFromFrame(frameConverted), *result);

        handler(result.get());
    });
}

auto ufeel_get_eye_tracking_calibration_progress(
    UFeelProcessor* processor, UFeelEyeTrackingCalibrationProgress* progress
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_get_eye_tracking_calibration_progress",
        processor,
        progress != nullptr,
        [progress](ProcessorBackend& backend) -> int32_t {
            *progress = {};

            const auto value = backend.getEyeTrackingCalibrationProgress();

            progress->targetsWithEnoughSamples =
                static_cast<int32_t>(value.targetsWithEnoughSamples);
            progress->targetCount = static_cast<int32_t>(value.targetCount);
            progress->samplesForCurrentTarget = static_cast<int32_t>(value.samplesForCurrentTarget);
            progress->requiredSamplesPerTarget =
                static_cast<int32_t>(value.requiredSamplesPerTarget);

            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_get_eye_tracking_calibration_diagnostics(
    UFeelProcessor* processor, UFeelEyeTrackingCalibrationDiagnostics* diagnostics
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_get_eye_tracking_calibration_diagnostics",
        processor,
        diagnostics != nullptr,
        [diagnostics](ProcessorBackend& backend) -> int32_t {
            *diagnostics = {};
            const auto value = backend.getEyeTrackingCalibrationDiagnostics();

            diagnostics->failureReason = static_cast<int32_t>(value.failureReason);

            diagnostics->inputTargetCount = static_cast<int32_t>(value.inputTargetCount);
            diagnostics->targetsWithEnoughRawSamples =
                static_cast<int32_t>(value.targetsWithEnoughRawSamples);
            diagnostics->targetsWithEnoughRetainedSamples =
                static_cast<int32_t>(value.targetsWithEnoughRetainedSamples);
            diagnostics->validTargetCount = static_cast<int32_t>(value.validTargetCount);

            diagnostics->minimumRetainedSamples =
                static_cast<int32_t>(value.minimumRetainedSamples);
            diagnostics->maximumRetainedSamples =
                static_cast<int32_t>(value.maximumRetainedSamples);

            diagnostics->horizontalSpan = static_cast<float>(value.horizontalSpan);
            diagnostics->verticalSpan = static_cast<float>(value.verticalSpan);

            diagnostics->meanCrossValidationError =
                static_cast<float>(value.meanCrossValidationError);
            diagnostics->maximumCrossValidationError =
                static_cast<float>(value.maximumCrossValidationError);
            diagnostics->crossValidationTargetsEvaluated =
                static_cast<int32_t>(value.crossValidationTargetsEvaluated);

            diagnostics->meanErrorExceeded = value.meanErrorExceeded ? 1 : 0;
            diagnostics->maximumErrorExceeded = value.maximumErrorExceeded ? 1 : 0;

            diagnostics->regressionFailures = static_cast<int32_t>(value.regressionFailures);
            diagnostics->invalidTargetCount = static_cast<int32_t>(value.invalidTargetCount);
            diagnostics->targetsWithInsufficientRawSamples =
                static_cast<int32_t>(value.targetsWithInsufficientRawSamples);
            diagnostics->targetsWithInsufficientRetainedSamples =
                static_cast<int32_t>(value.targetsWithInsufficientRetainedSamples);

            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_save_eye_tracking_calibration_profile(
    UFeelProcessor* processor, const char* utf8Path
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_save_eye_tracking_calibration_profile",
        processor,
        isNonEmpty(utf8Path),
        [utf8Path](ProcessorBackend& backend) -> int32_t {
            return backend.saveEyeTrackingCalibrationProfile(utf8Path)
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_EYE_TRACKING_PROFILE_FAILED;
        }
    );
}

auto ufeel_load_eye_tracking_calibration_profile(
    UFeelProcessor* processor, const char* utf8Path
) -> int32_t
{
    return guardedFeature<EyeTracking>(
        "ufeel_load_eye_tracking_calibration_profile",
        processor,
        isNonEmpty(utf8Path),
        [utf8Path](ProcessorBackend& backend) -> int32_t {
            return backend.loadEyeTrackingCalibrationProfile(utf8Path)
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_EYE_TRACKING_PROFILE_FAILED;
        }
    );
}

auto ufeel_create_eye_tracking_result() -> UFeelEyeTrackingResult*
{
    return guarded(
        "ufeel_create_eye_tracking_result",
        static_cast<UFeelEyeTrackingResult*>(nullptr),
        [] -> UFeelEyeTrackingResult* {
            auto* result = new UFeelEyeTrackingResult{};

            *result = {};
            return result;
        }
    );
}

void ufeel_free_eye_tracking_result(
    UFeelEyeTrackingResult* eyetracking
)
{
    guardedVoid("ufeel_free_eye_tracking_result", [eyetracking] -> void {
        if (eyetracking == nullptr)
        {
            return;
        }

        delete eyetracking;
    });
}
}
