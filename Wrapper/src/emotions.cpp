#include "DataProcessor.hpp"
#include "Emotions/EmotionResult.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/FrameConversion.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "internal/WrapperAllocator.hpp"
#include "opencv2/core/mat.hpp"
#include "ufeel.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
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
using ufeel::internal::WrapperAllocator;

namespace
{

void freePairs(
    UFeelPair* pairs, int32_t count
)
{
    if (pairs == nullptr)
    {
        return;
    }
    for (auto& pair : std::span<UFeelPair>(pairs, static_cast<std::size_t>(count)))
    {
        std::free(pair.name);
    }
    delete[] pairs;
}

void clearEmotionPayload(
    UFeelEmotionsResult& result
)
{
    freePairs(result.emotions, result.count);
    freePairs(result.scores, result.scoreCount);
    result = {};
}

struct EmotionResultDeleter
{
    void operator()(
        UFeelEmotionsResult* result
    ) const
    {
        if (result != nullptr)
        {
            clearEmotionPayload(*result);
            delete result;
        }
    }
};

auto toUFeelEmotionsStatus(
    EmotionStatus status
) -> int32_t
{
    switch (status)
    {
    case EmotionStatus::FaceUnavailable:
        return UFEEL_EMOTIONS_STATUS_FACE_UNAVAILABLE;
    case EmotionStatus::Valid:
        return UFEEL_EMOTIONS_STATUS_VALID;
    case EmotionStatus::FrameUnavailable:
        return UFEEL_EMOTIONS_STATUS_FRAME_UNAVAILABLE;
    case EmotionStatus::NoEmotion:
        return UFEEL_EMOTIONS_STATUS_NO_EMOTION;
    case EmotionStatus::Calibrating:
        return UFEEL_EMOTIONS_STATUS_CALIBRATING;
    }
    return UFEEL_EMOTIONS_STATUS_INTERNAL_ERROR;
}

auto toUFeelAffect(
    const std::optional<Affect>& affect
) -> UFeelAffect
{
    if (!affect)
    {
        return {};
    }
    return {
        .source = affect->source == AffectSource::Model ? UFEEL_AFFECT_SOURCE_MODEL
                                                        : UFEEL_AFFECT_SOURCE_EMOTIONS,
        .valence = affect->valence,
        .arousal = affect->arousal,
    };
}

auto convertEmotionsResultToUFeelPair(
    const std::map<std::string, float>& emotions, WrapperAllocator& allocator
) -> UFeelPair*
{
    if (emotions.empty() ||
        emotions.size() > static_cast<size_t>(std::numeric_limits<int32_t>::max()))
    {
        return static_cast<UFeelPair*>(nullptr);
    }

    auto output = std::unique_ptr<UFeelPair[]>(allocator.allocateEmotionPairs(emotions.size()));

    if (!output)
    {
        return static_cast<UFeelPair*>(nullptr);
    }

    auto emotion = emotions.begin();
    for (auto& pair : std::span<UFeelPair>(output.get(), emotions.size()))
    {
        const auto& [name, value] = *emotion++;
        pair.name = allocator.duplicateString(name);
        if (pair.name == nullptr)
        {
            for (auto& allocatedPair : std::span<UFeelPair>(output.get(), emotions.size()))
            {
                std::free(allocatedPair.name);
            }

            return static_cast<UFeelPair*>(nullptr);
        }

        pair.value = static_cast<float>(value);
    }

    return output.release();
}

auto fillEmotionsResult(
    const EmotionResult& source, UFeelEmotionsResult& target, WrapperAllocator& allocator
) -> bool
{
    target.emotions = convertEmotionsResultToUFeelPair(source.emotions, allocator);
    if (!source.emotions.empty() && target.emotions == nullptr)
    {
        target.status = UFEEL_EMOTIONS_STATUS_INTERNAL_ERROR;
        return false;
    }
    target.count = static_cast<int32_t>(source.emotions.size());

    target.scores = convertEmotionsResultToUFeelPair(source.scores, allocator);
    if (!source.scores.empty() && target.scores == nullptr)
    {
        target.status = UFEEL_EMOTIONS_STATUS_INTERNAL_ERROR;
        return false;
    }
    target.scoreCount = static_cast<int32_t>(source.scores.size());

    if (source.face)
    {
        target.hasFace = 1;
        target.face = {
            .x = source.face->x,
            .y = source.face->y,
            .width = source.face->width,
            .height = source.face->height,
        };
    }

    target.affect = toUFeelAffect(source.affect);
    target.status = toUFeelEmotionsStatus(source.status);
    return true;
}

} // namespace

extern "C" {

auto ufeel_update_emotions(
    UFeelProcessor* processor
) -> int32_t
{
    return guarded(
        "ufeel_update_emotions", int32_t{UFEEL_STATUS_INTERNAL_ERROR}, [processor] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            const auto updateStatus = processor->processor->updateEmotions();
            if (updateStatus != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(updateStatus);
            }

            return processor->processor->getEmotions().status == EmotionStatus::Valid
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_NO_EMOTIONS;
        }
    );
}

auto ufeel_update_emotions_from_frame(
    UFeelProcessor* processor, const UFeelFrame* frame
) -> int32_t
{
    return guarded(
        "ufeel_update_emotions_from_frame",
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

            const auto updateStatus = processor->processor->updateEmotionsFromFrame(frameConverted);
            if (updateStatus != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(updateStatus);
            }

            return processor->processor->getEmotions().status == EmotionStatus::Valid
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_NO_EMOTIONS;
        }
    );
}

auto ufeel_get_emotions_result(
    UFeelProcessor* processor, UFeelEmotionsResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_emotions_result",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, result] -> int32_t {
            if (result == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }

            clearEmotionPayload(*result);
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            if (!processor->processor->isSupported(Emotions))
            {
                result->status = UFEEL_EMOTIONS_STATUS_UNSUPPORTED_FEATURE;
                return UFEEL_STATUS_NO_EMOTIONS;
            }

            const auto& emotionResult = processor->processor->getEmotions();

            if (!fillEmotionsResult(emotionResult, *result, *processor->allocator))
            {
                return UFEEL_STATUS_INTERNAL_ERROR;
            }
            if (emotionResult.status == EmotionStatus::Valid)
            {
                return UFEEL_STATUS_OK;
            }

            return emotionResult.status == EmotionStatus::FrameUnavailable
                       ? UFEEL_STATUS_INVALID_FRAME
                       : UFEEL_STATUS_NO_EMOTIONS;
        }
    );
}

void ufeel_get_emotions_result_from_frame(
    UFeelProcessor* processor,
    const UFeelFrame* frame,
    void (*handler)(UFeelEmotionsResult* emotions)
)
{
    guardedVoid("ufeel_get_emotions_result_from_frame", [processor, frame, handler] -> void {
        if (handler == nullptr)
        {
            throw std::invalid_argument("emotion result handler must not be null");
        }

        auto result =
            std::unique_ptr<UFeelEmotionsResult, EmotionResultDeleter>(new UFeelEmotionsResult{});

        if (processor == nullptr)
        {
            result->status = UFEEL_EMOTIONS_STATUS_INVALID_PROCESSOR;
            handler(result.get());
            return;
        }

        const cv::Mat frameConverted = convertFrame(frame, FrameCopyPolicy::Borrow);

        if (frameConverted.empty())
        {
            result->status = UFEEL_EMOTIONS_STATUS_FRAME_UNAVAILABLE;
            handler(result.get());
            return;
        }
        const auto emotionResult = processor->processor->getEmotionsFromFrame(frameConverted);

        if (!fillEmotionsResult(emotionResult, *result, *processor->allocator))
        {
            clearEmotionPayload(*result);
            result->status = UFEEL_EMOTIONS_STATUS_INTERNAL_ERROR;
        }

        handler(result.get());
    });
}

auto ufeel_create_emotions_result() -> UFeelEmotionsResult*
{
    return guarded(
        "ufeel_create_emotions_result",
        static_cast<UFeelEmotionsResult*>(nullptr),
        [] -> UFeelEmotionsResult* {
            auto* result = new UFeelEmotionsResult{};

            *result = {};
            return result;
        }
    );
}

void ufeel_free_emotions_result(
    UFeelEmotionsResult* emotions
)
{
    guardedVoid("ufeel_free_emotions_result", [emotions] -> void {
        if (emotions == nullptr)
        {
            return;
        }
        clearEmotionPayload(*emotions);
        delete emotions;
    });
}

auto ufeel_begin_emotion_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_begin_emotion_calibration", processor, [](ProcessorBackend& backend) -> int32_t {
            return backend.beginEmotionCalibration() ? UFEEL_STATUS_OK
                                                     : UFEEL_STATUS_EMOTION_CALIBRATION_FAILED;
        }
    );
}

auto ufeel_set_emotion_calibration_target(
    UFeelProcessor* processor, const char* utf8Emotion
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_set_emotion_calibration_target",
        processor,
        isNonEmpty(utf8Emotion),
        [utf8Emotion](ProcessorBackend& backend) -> int32_t {
            return backend.setEmotionCalibrationTarget(utf8Emotion) ? UFEEL_STATUS_OK
                                                                    : UFEEL_STATUS_INVALID_STATE;
        }
    );
}

auto ufeel_finish_emotion_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_finish_emotion_calibration", processor, [](ProcessorBackend& backend) -> int32_t {
            return backend.finishEmotionCalibration() ? UFEEL_STATUS_OK
                                                      : UFEEL_STATUS_EMOTION_CALIBRATION_FAILED;
        }
    );
}

auto ufeel_cancel_emotion_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_cancel_emotion_calibration", processor, [](ProcessorBackend& backend) -> int32_t {
            backend.cancelEmotionCalibration();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_clear_emotion_calibration(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_clear_emotion_calibration", processor, [](ProcessorBackend& backend) -> int32_t {
            backend.clearEmotionCalibration();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_get_emotion_calibration_progress(
    UFeelProcessor* processor, UFeelEmotionCalibrationProgress* progress
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_get_emotion_calibration_progress",
        processor,
        progress != nullptr,
        [progress](ProcessorBackend& backend) -> int32_t {
            const auto value = backend.getEmotionCalibrationProgress();
            *progress = {
                .targetsWithEnoughSamples = static_cast<int32_t>(value.targetsWithEnoughSamples),
                .targetCount = static_cast<int32_t>(value.targetCount),
                .samplesForCurrentTarget = static_cast<int32_t>(value.samplesForCurrentTarget),
                .requiredSamplesPerTarget = static_cast<int32_t>(value.requiredSamplesPerTarget),
            };
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_get_emotion_calibration_diagnostics(
    UFeelProcessor* processor, UFeelEmotionCalibrationDiagnostics* diagnostics
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_get_emotion_calibration_diagnostics",
        processor,
        diagnostics != nullptr,
        [diagnostics](ProcessorBackend& backend) -> int32_t {
            const auto value = backend.getEmotionCalibrationDiagnostics();
            *diagnostics = {
                .failureReason = static_cast<int32_t>(value.failureReason),
                .targetCount = static_cast<int32_t>(value.targetCount),
                .targetsWithEnoughSamples = static_cast<int32_t>(value.targetsWithEnoughSamples),
                .minimumSamples = static_cast<int32_t>(value.minimumSamples),
                .maximumSamples = static_cast<int32_t>(value.maximumSamples),
                .meanAccuracy = static_cast<float>(value.meanAccuracy),
                .weakestTarget =
                    value.weakestTarget ? static_cast<int32_t>(*value.weakestTarget) : -1,
                .weakestTargetAccuracy = static_cast<float>(value.weakestTargetAccuracy),
            };
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_save_emotion_calibration_profile(
    UFeelProcessor* processor, const char* utf8Path
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_save_emotion_calibration_profile",
        processor,
        isNonEmpty(utf8Path),
        [utf8Path](ProcessorBackend& backend) -> int32_t {
            return backend.saveEmotionCalibrationProfile(utf8Path)
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_EMOTION_PROFILE_FAILED;
        }
    );
}

auto ufeel_load_emotion_calibration_profile(
    UFeelProcessor* processor, const char* utf8Path
) -> int32_t
{
    return guardedFeature<Emotions>(
        "ufeel_load_emotion_calibration_profile",
        processor,
        isNonEmpty(utf8Path),
        [utf8Path](ProcessorBackend& backend) -> int32_t {
            return backend.loadEmotionCalibrationProfile(utf8Path)
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_EMOTION_PROFILE_FAILED;
        }
    );
}
}
