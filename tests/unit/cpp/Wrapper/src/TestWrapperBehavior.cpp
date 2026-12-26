#include "DataProcessor.hpp"
#include "Emotions/EmotionResult.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "Utils/CameraList.hpp"
#include "Wrapper/support/ProcessorBackendFake.hpp"
#include "internal/WrapperAllocator.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "ufeel.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <gtest/gtest.h>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace
{

class TestWrapperAllocator final : public ufeel::internal::WrapperAllocator
{
public:

    bool failFrame = false;
    bool failFrameData = false;
    bool failEmotionPairs = false;
    bool failMicrophones = false;
    bool failCameras = false;
    bool failSpeechWords = false;
    int32_t failStringAt = -1;
    int32_t stringAllocations = 0;

    [[nodiscard]] auto createFrame() noexcept -> UFeelFrame* override
    {
        return failFrame ? nullptr : new (std::nothrow) UFeelFrame{};
    }

    [[nodiscard]] auto allocateFrameData(
        std::size_t size
    ) noexcept -> std::uint8_t* override
    {
        return failFrameData ? nullptr : static_cast<std::uint8_t*>(std::malloc(size));
    }

    [[nodiscard]] auto allocateEmotionPairs(
        std::size_t count
    ) noexcept -> UFeelPair* override
    {
        return failEmotionPairs ? nullptr : new (std::nothrow) UFeelPair[count]{};
    }

    [[nodiscard]] auto allocateMicrophones(
        std::size_t count
    ) noexcept -> UFeelMicrophone* override
    {
        return failMicrophones ? nullptr : new (std::nothrow) UFeelMicrophone[count]{};
    }

    [[nodiscard]] auto allocateCameras(
        std::size_t count
    ) noexcept -> UFeelCamera* override
    {
        return failCameras ? nullptr : new (std::nothrow) UFeelCamera[count]{};
    }

    [[nodiscard]] auto allocateSpeechWords(
        std::size_t count
    ) noexcept -> UFeelSpeechWord* override
    {
        return failSpeechWords ? nullptr : new (std::nothrow) UFeelSpeechWord[count]{};
    }

    [[nodiscard]] auto duplicateString(
        const std::string& value
    ) noexcept -> char* override
    {
        const auto allocation = stringAllocations++;
        if (allocation == failStringAt)
        {
            return nullptr;
        }

        auto* result = static_cast<char*>(std::malloc(value.size() + 1));
        if (result != nullptr)
        {
            std::memcpy(result, value.c_str(), value.size() + 1);
        }
        return result;
    }
};

struct TestProcessor
{
    std::unique_ptr<ProcessorBackendFake> ownedBackend = std::make_unique<ProcessorBackendFake>();
    ProcessorBackendFake* backend = ownedBackend.get();
    TestWrapperAllocator allocator;
    UFeelProcessor processor{std::move(ownedBackend), allocator};
};

struct EmotionCallbackValue
{
    int32_t status = -1;
    int32_t count = -1;
    std::string firstName;
};

auto emotionCallbackValue() -> EmotionCallbackValue&
{
    static EmotionCallbackValue value;
    return value;
}

auto eyeTrackingCallbackValue() -> UFeelEyeTrackingResult&
{
    static UFeelEyeTrackingResult result{};
    return result;
}

void recordEmotionResult(
    UFeelEmotionsResult* result
)
{
    auto& value = emotionCallbackValue();
    value.status = result->status;
    value.count = result->count;
    value.firstName = result->count > 0 ? result->emotions[0].name : "";
}

void recordEyeTrackingResult(
    UFeelEyeTrackingResult* result
)
{
    eyeTrackingCallbackValue() = *result;
}

auto makeFrame(
    std::array<std::uint8_t, 12>& pixels
) -> UFeelFrame
{
    return {
        .data = pixels.data(),
        .width = 2,
        .height = 2,
        .channels = 3,
        .stride = 6,
        .dataSize = pixels.size(),
    };
}

} // namespace

TEST(
    WrapperBehaviorTest, ProcessorUpdateAndFrameApisMapBackendStatuses
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);

    test.backend->updateStatus = DataProcessorStatus::InvalidFrame;
    EXPECT_EQ(ufeel_update(&test.processor, 0), UFEEL_STATUS_INVALID_FRAME);
    test.backend->updateStatus = DataProcessorStatus::InvalidDetectionType;
    EXPECT_EQ(ufeel_update(&test.processor, 0), UFEEL_STATUS_INVALID_ARGUMENT);
    test.backend->updateStatus = DataProcessorStatus::UnsupportedFeature;
    EXPECT_EQ(ufeel_update(&test.processor, 0), UFEEL_STATUS_UNSUPPORTED_FEATURE);
    test.backend->updateStatus = DataProcessorStatus::Ok;
    EXPECT_EQ(ufeel_update(&test.processor, 0), UFEEL_STATUS_OK);
    test.backend->throwOnUpdate = true;
    EXPECT_EQ(ufeel_update(&test.processor, 0), UFEEL_STATUS_INTERNAL_ERROR);
    test.backend->throwOnUpdate = false;
    test.backend->throwUnknownOnUpdate = true;
    EXPECT_EQ(ufeel_update(&test.processor, 0), UFEEL_STATUS_INTERNAL_ERROR);
    test.backend->throwUnknownOnUpdate = false;
    test.backend->updateStatus = static_cast<DataProcessorStatus>(255);
    EXPECT_EQ(ufeel_update(&test.processor, 0), UFEEL_STATUS_INTERNAL_ERROR);

    test.backend->updateFrameStatus = DataProcessorStatus::FrameUnavailable;
    EXPECT_EQ(ufeel_update_frame(&test.processor), UFEEL_STATUS_INVALID_FRAME);
    test.backend->updateFrameStatus = DataProcessorStatus::CameraUnavailable;
    EXPECT_EQ(ufeel_update_frame(&test.processor), UFEEL_STATUS_CAMERA_UNAVAILABLE);
    test.backend->setFrameStatus = DataProcessorStatus::InvalidFrame;
    EXPECT_EQ(ufeel_set_frame(&test.processor, &frame), UFEEL_STATUS_INVALID_FRAME);
    test.backend->setFrameStatus = DataProcessorStatus::Ok;
    EXPECT_EQ(ufeel_set_frame(&test.processor, &frame), UFEEL_STATUS_OK);

    test.backend->updateStatus = DataProcessorStatus::InvalidDetectionType;
    EXPECT_EQ(ufeel_update_from_frame(&test.processor, 0, &frame), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_update_from_frame(&test.processor, 0, nullptr), UFEEL_STATUS_INVALID_FRAME);
    test.backend->updateStatus = DataProcessorStatus::FrameUnavailable;
    EXPECT_EQ(ufeel_update_from_frame(&test.processor, 0, &frame), UFEEL_STATUS_INVALID_FRAME);
    test.backend->updateStatus = DataProcessorStatus::Ok;
    test.backend->updateFrameStatus = DataProcessorStatus::Ok;
    EXPECT_EQ(ufeel_update_frame(&test.processor), UFEEL_STATUS_OK);

    std::unique_ptr<UFeelFrame, decltype(&ufeel_free_frame)> copy(
        ufeel_get_frame(&test.processor), &ufeel_free_frame
    );
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->dataSize, pixels.size());
    EXPECT_EQ(copy->width, 2);

    UFeelFrame info{};
    EXPECT_EQ(ufeel_get_frame_info(&test.processor, &info), UFEEL_STATUS_OK);
    EXPECT_EQ(info.stride, 6);
    EXPECT_EQ(info.dataSize, pixels.size());
    EXPECT_EQ(info.data, nullptr);

    test.backend->frame.release();
    EXPECT_EQ(
        ufeel_update_from_current_frame(&test.processor, Emotions), UFEEL_STATUS_INVALID_FRAME
    );
    EXPECT_EQ(ufeel_update_from_current_frame(&test.processor, HeartRate), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_frame(&test.processor, &frame), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_update_from_current_frame(&test.processor, Emotions), UFEEL_STATUS_OK);

    std::array<std::uint8_t, 12> output{};
    EXPECT_EQ(ufeel_copy_frame(&test.processor, output.data(), 12), UFEEL_STATUS_OK);
    EXPECT_EQ(output, pixels);
    EXPECT_EQ(ufeel_copy_frame(&test.processor, output.data(), 11), UFEEL_STATUS_INVALID_ARGUMENT);
}

TEST(
    WrapperBehaviorTest, ProcessorForwardsEmotionAndEyeTrackingUpdates
)
{
    TestProcessor test;

    test.backend->emotionStatus = DataProcessorStatus::InvalidFrame;
    EXPECT_EQ(ufeel_update_emotions(&test.processor), UFEEL_STATUS_INVALID_FRAME);

    test.backend->eyeTrackingStatus = DataProcessorStatus::InvalidDetectionType;
    EXPECT_EQ(ufeel_update_eye_tracking(&test.processor), UFEEL_STATUS_INVALID_ARGUMENT);
}

TEST(
    WrapperBehaviorTest, EyeTrackingApiMapsResultAndCalibrationDiagnostics
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    const auto frame = makeFrame(pixels);

    test.backend->eyeTracking.status = EyeTrackingStatus::Valid;
    EXPECT_EQ(ufeel_update_eye_tracking_from_frame(&test.processor, &frame), UFEEL_STATUS_OK);

    test.backend->eyeTracking.status = EyeTrackingStatus::FaceUnavailable;
    EXPECT_EQ(
        ufeel_update_eye_tracking_from_frame(&test.processor, &frame), UFEEL_STATUS_NO_EYE_TRACKING
    );

    UFeelEyeTrackingCalibrationDiagnostics diagnostics{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_diagnostics(&test.processor, &diagnostics),
        UFEEL_STATUS_OK
    );
    EXPECT_EQ(diagnostics.meanErrorExceeded, 1);
    EXPECT_EQ(diagnostics.maximumErrorExceeded, 0);

    test.backend->eyeTrackingCalibrationDiagnostics.meanErrorExceeded = false;
    test.backend->eyeTrackingCalibrationDiagnostics.maximumErrorExceeded = true;
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_diagnostics(&test.processor, &diagnostics),
        UFEEL_STATUS_OK
    );
    EXPECT_EQ(diagnostics.meanErrorExceeded, 0);
    EXPECT_EQ(diagnostics.maximumErrorExceeded, 1);
}

TEST(
    WrapperBehaviorTest, FrameResultReportsAllocationFailures
)
{
    TestProcessor test;
    test.backend->frame = cv::Mat(2, 2, CV_8UC3);

    test.allocator.failFrame = true;
    EXPECT_EQ(ufeel_get_frame(&test.processor), nullptr);

    test.allocator.failFrame = false;
    test.allocator.failFrameData = true;
    EXPECT_EQ(ufeel_get_frame(&test.processor), nullptr);
}

TEST(
    WrapperBehaviorTest, ConvertsBackendExceptionsIntoSafeApiResults
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);

    test.backend->throwOnFrame = true;
    EXPECT_EQ(ufeel_get_frame(&test.processor), nullptr);
    UFeelFrame frameInfo{};
    EXPECT_EQ(ufeel_get_frame_info(&test.processor, &frameInfo), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(ufeel_copy_frame(&test.processor, pixels.data(), 12), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(
        ufeel_copy_frame_bgra(&test.processor, pixels.data(), 8, 2, 2), UFEEL_STATUS_INTERNAL_ERROR
    );
    test.backend->throwOnFrame = false;

    test.backend->throwOnEmotion = true;
    EXPECT_EQ(ufeel_update_emotions(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(
        ufeel_update_emotions_from_frame(&test.processor, &frame), UFEEL_STATUS_INTERNAL_ERROR
    );
    UFeelEmotionsResult emotions{};
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, &emotions), UFEEL_STATUS_INTERNAL_ERROR);
    emotionCallbackValue() = {};
    ufeel_get_emotions_result_from_frame(&test.processor, &frame, recordEmotionResult);
    EXPECT_EQ(emotionCallbackValue().status, -1);
    test.backend->throwOnEmotion = false;

    test.backend->throwOnEyeTracking = true;
    EXPECT_EQ(ufeel_update_eye_tracking(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(
        ufeel_update_eye_tracking_from_frame(&test.processor, &frame), UFEEL_STATUS_INTERNAL_ERROR
    );
    UFeelEyeTrackingResult eyeTracking{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_result(&test.processor, &eyeTracking), UFEEL_STATUS_INTERNAL_ERROR
    );
    eyeTrackingCallbackValue() = {};
    ufeel_get_eye_tracking_result_from_frame(&test.processor, &frame, recordEyeTrackingResult);
    EXPECT_EQ(eyeTrackingCallbackValue().status, 0);
    test.backend->throwOnEyeTracking = false;

    test.backend->throwOnSpeech = true;
    EXPECT_EQ(ufeel_update_speech_to_text(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    auto* speech = ufeel_create_speech_to_text_result();
    ASSERT_NE(speech, nullptr);
    EXPECT_EQ(
        ufeel_get_speech_to_text_result(&test.processor, speech), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(speech->speech, nullptr);
    ufeel_free_speech_to_text_result(speech);
    UFeelMicrophonesResult microphones{};
    EXPECT_EQ(
        ufeel_get_microphones_result(&test.processor, &microphones), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(microphones.microphones, nullptr);
    EXPECT_EQ(ufeel_set_microphone(&test.processor, "USB"), UFEEL_STATUS_INTERNAL_ERROR);
    int32_t changed = 1;
    EXPECT_EQ(
        ufeel_get_microphones_changed(&test.processor, &changed), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(changed, 0);
    test.backend->throwOnSpeech = false;

    test.backend->throwOnHeartRate = true;
    EXPECT_EQ(ufeel_update_heart_rate(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    UFeelHeartRateResult heartRate{};
    EXPECT_EQ(
        ufeel_get_heart_rate_result(&test.processor, &heartRate), UFEEL_STATUS_INTERNAL_ERROR
    );
    test.backend->throwOnHeartRate = false;

    test.backend->throwOnEyeTrackingCalibration = true;
    EXPECT_EQ(ufeel_begin_eye_tracking_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(
        ufeel_set_eye_tracking_calibration_target(&test.processor, 0.1F, 0.1F),
        UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(ufeel_finish_eye_tracking_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(ufeel_cancel_eye_tracking_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(ufeel_clear_eye_tracking_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(
        ufeel_set_eye_tracking_head_weight(&test.processor, 0.0F), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(
        ufeel_correct_eye_tracking_drift(&test.processor, 0.5F, 0.5F), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(
        ufeel_reset_eye_tracking_drift_correction(&test.processor), UFEEL_STATUS_INTERNAL_ERROR
    );
    UFeelEyeTrackingCalibrationProgress progress{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_progress(&test.processor, &progress),
        UFEEL_STATUS_INTERNAL_ERROR
    );
    UFeelEyeTrackingCalibrationDiagnostics diagnostics{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_diagnostics(&test.processor, &diagnostics),
        UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(
        ufeel_save_eye_tracking_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(
        ufeel_load_eye_tracking_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_INTERNAL_ERROR
    );

    test.backend->throwOnEyeTrackingCalibration = false;
    test.backend->throwUnknownOnEyeTrackingCalibration = true;
    EXPECT_EQ(ufeel_cancel_eye_tracking_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
}

TEST(
    WrapperBehaviorTest, EmotionCalibrationApisMapResultsAndCopyDiagnostics
)
{
    TestProcessor test;

    EXPECT_EQ(ufeel_begin_emotion_calibration(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_emotion_calibration_target(&test.processor, "sad"), UFEEL_STATUS_OK);
    EXPECT_EQ(
        ufeel_set_emotion_calibration_target(&test.processor, nullptr),
        UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(
        ufeel_set_emotion_calibration_target(&test.processor, ""), UFEEL_STATUS_INVALID_ARGUMENT
    );
    test.backend->emotionCalibrationTargetAccepted = false;
    EXPECT_EQ(
        ufeel_set_emotion_calibration_target(&test.processor, "joy"), UFEEL_STATUS_INVALID_STATE
    );
    EXPECT_EQ(test.backend->emotionCalibrationTargets, (std::vector<std::string>{"sad"}));

    test.backend->emotionCalibrationFinished = false;
    EXPECT_EQ(
        ufeel_finish_emotion_calibration(&test.processor), UFEEL_STATUS_EMOTION_CALIBRATION_FAILED
    );
    test.backend->emotionCalibrationFinished = true;
    EXPECT_EQ(ufeel_finish_emotion_calibration(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_cancel_emotion_calibration(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_clear_emotion_calibration(&test.processor), UFEEL_STATUS_OK);
    EXPECT_TRUE(test.backend->emotionCalibrationCleared);
    test.backend->emotionCalibrationSupported = false;
    EXPECT_EQ(
        ufeel_begin_emotion_calibration(&test.processor), UFEEL_STATUS_EMOTION_CALIBRATION_FAILED
    );

    UFeelEmotionCalibrationProgress progress{};
    EXPECT_EQ(
        ufeel_get_emotion_calibration_progress(&test.processor, nullptr),
        UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(ufeel_get_emotion_calibration_progress(&test.processor, &progress), UFEEL_STATUS_OK);
    EXPECT_EQ(progress.targetsWithEnoughSamples, 3);
    EXPECT_EQ(progress.targetCount, 7);
    EXPECT_EQ(progress.samplesForCurrentTarget, 12);
    EXPECT_EQ(progress.requiredSamplesPerTarget, 20);

    UFeelEmotionCalibrationDiagnostics diagnostics{};
    EXPECT_EQ(
        ufeel_get_emotion_calibration_diagnostics(&test.processor, &diagnostics), UFEEL_STATUS_OK
    );
    EXPECT_EQ(diagnostics.failureReason, 6);
    EXPECT_EQ(diagnostics.minimumSamples, 21);
    EXPECT_EQ(diagnostics.maximumSamples, 56);
    EXPECT_FLOAT_EQ(diagnostics.meanAccuracy, 0.42F);
    EXPECT_EQ(diagnostics.weakestTarget, 5);
    EXPECT_FLOAT_EQ(diagnostics.weakestTargetAccuracy, 0.1F);
    test.backend->emotionCalibrationDiagnostics.weakestTarget.reset();
    EXPECT_EQ(
        ufeel_get_emotion_calibration_diagnostics(&test.processor, &diagnostics), UFEEL_STATUS_OK
    );
    EXPECT_EQ(diagnostics.weakestTarget, -1);

    EXPECT_EQ(ufeel_save_emotion_calibration_profile(&test.processor, "profile"), UFEEL_STATUS_OK);
    EXPECT_EQ(
        ufeel_save_emotion_calibration_profile(&test.processor, ""), UFEEL_STATUS_INVALID_ARGUMENT
    );
    test.backend->emotionProfileSaved = false;
    EXPECT_EQ(
        ufeel_save_emotion_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_EMOTION_PROFILE_FAILED
    );
    EXPECT_EQ(ufeel_load_emotion_calibration_profile(&test.processor, "profile"), UFEEL_STATUS_OK);
    EXPECT_EQ(
        ufeel_load_emotion_calibration_profile(&test.processor, nullptr),
        UFEEL_STATUS_INVALID_ARGUMENT
    );
    test.backend->emotionProfileLoaded = false;
    EXPECT_EQ(
        ufeel_load_emotion_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_EMOTION_PROFILE_FAILED
    );

    test.backend->emotions = {.status = EmotionStatus::Calibrating, .emotions = {}};
    UFeelEmotionsResult result{};
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, &result), UFEEL_STATUS_NO_EMOTIONS);
    EXPECT_EQ(result.status, UFEEL_EMOTIONS_STATUS_CALIBRATING);
}

TEST(
    WrapperBehaviorTest, CalibrationApisReportFeaturesTheBackendDoesNotSupport
)
{
    TestProcessor test;
    test.backend->unsupportedFeatures = Emotions | EyeTracking;
    test.backend->throwOnEmotionCalibration = true;
    test.backend->throwOnEyeTrackingCalibration = true;
    UFeelEmotionCalibrationProgress emotionProgress{};
    UFeelEmotionCalibrationDiagnostics emotionDiagnostics{};
    UFeelEyeTrackingCalibrationProgress eyeTrackingProgress{};
    UFeelEyeTrackingCalibrationDiagnostics eyeTrackingDiagnostics{};
    auto* processor = &test.processor;

    for (const auto status : {
             ufeel_begin_emotion_calibration(processor),
             ufeel_set_emotion_calibration_target(processor, "sad"),
             ufeel_finish_emotion_calibration(processor),
             ufeel_cancel_emotion_calibration(processor),
             ufeel_clear_emotion_calibration(processor),
             ufeel_get_emotion_calibration_progress(processor, &emotionProgress),
             ufeel_get_emotion_calibration_diagnostics(processor, &emotionDiagnostics),
             ufeel_save_emotion_calibration_profile(processor, "profile"),
             ufeel_load_emotion_calibration_profile(processor, "profile"),
             ufeel_begin_eye_tracking_calibration(processor),
             ufeel_set_eye_tracking_calibration_target(processor, 0.5F, 0.5F),
             ufeel_finish_eye_tracking_calibration(processor),
             ufeel_cancel_eye_tracking_calibration(processor),
             ufeel_clear_eye_tracking_calibration(processor),
             ufeel_get_eye_tracking_calibration_progress(processor, &eyeTrackingProgress),
             ufeel_get_eye_tracking_calibration_diagnostics(processor, &eyeTrackingDiagnostics),
             ufeel_save_eye_tracking_calibration_profile(processor, "profile"),
             ufeel_load_eye_tracking_calibration_profile(processor, "profile"),
             ufeel_correct_eye_tracking_drift(processor, 0.5F, 0.5F),
             ufeel_reset_eye_tracking_drift_correction(processor),
         })
    {
        EXPECT_EQ(status, UFEEL_STATUS_UNSUPPORTED_FEATURE);
    }
}

TEST(
    WrapperBehaviorTest, EmotionCalibrationApisReportExceptions
)
{
    TestProcessor test;
    test.backend->throwOnEmotionCalibration = true;
    UFeelEmotionCalibrationProgress progress{};
    UFeelEmotionCalibrationDiagnostics diagnostics{};

    EXPECT_EQ(ufeel_begin_emotion_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(
        ufeel_set_emotion_calibration_target(&test.processor, "happy"), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(ufeel_finish_emotion_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(ufeel_cancel_emotion_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(ufeel_clear_emotion_calibration(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(
        ufeel_get_emotion_calibration_progress(&test.processor, &progress),
        UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(
        ufeel_get_emotion_calibration_diagnostics(&test.processor, &diagnostics),
        UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(
        ufeel_save_emotion_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(
        ufeel_load_emotion_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_INTERNAL_ERROR
    );
}

TEST(
    WrapperBehaviorTest, FrameCopyValidatesLayoutAndConvertsSupportedChannelCounts
)
{
    TestProcessor test;
    std::array<std::uint8_t, 4> pixels{17, 34, 51, 68};
    std::array<std::uint8_t, 16> output{};
    UFeelFrame input{
        .data = pixels.data(),
        .width = 2,
        .height = 2,
        .channels = 1,
        .stride = 2,
        .dataSize = pixels.size(),
    };

    ASSERT_EQ(ufeel_set_frame(&test.processor, &input), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_copy_frame_bgra(&test.processor, output.data(), 8, 2, 2), UFEEL_STATUS_OK);
    EXPECT_EQ(output.at(0), 17U);
    EXPECT_EQ(output.at(3), 255U);
    EXPECT_EQ(
        ufeel_copy_frame_bgra(&test.processor, output.data(), 8, 1, 2),
        UFEEL_STATUS_INVALID_ARGUMENT
    );

    std::array<std::uint8_t, 12> rgb{};
    input = {
        .data = rgb.data(),
        .width = 2,
        .height = 2,
        .channels = 3,
        .stride = 6,
        .dataSize = rgb.size(),
    };
    ASSERT_EQ(ufeel_set_frame(&test.processor, &input), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_copy_frame_bgra(&test.processor, output.data(), 8, 2, 2), UFEEL_STATUS_OK);

    std::array<std::uint8_t, 16> rgba{};
    input = {
        .data = rgba.data(),
        .width = 2,
        .height = 2,
        .channels = 4,
        .stride = 8,
        .dataSize = rgba.size(),
    };
    ASSERT_EQ(ufeel_set_frame(&test.processor, &input), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_copy_frame_bgra(&test.processor, output.data(), 8, 2, 2), UFEEL_STATUS_OK);

    std::array<std::uint8_t, 8> twoChannel{};
    input.data = twoChannel.data();
    input.channels = 2;
    input.stride = 4;
    input.dataSize = twoChannel.size();
    ASSERT_EQ(ufeel_set_frame(&test.processor, &input), UFEEL_STATUS_OK);
    EXPECT_EQ(
        ufeel_copy_frame_bgra(&test.processor, output.data(), 8, 2, 2), UFEEL_STATUS_INVALID_FRAME
    );
    EXPECT_EQ(
        ufeel_copy_frame_bgra(&test.processor, output.data(), 7, 2, 2),
        UFEEL_STATUS_INVALID_ARGUMENT
    );

    test.backend->frame = cv::Mat(2, 2, CV_16UC1);
    EXPECT_EQ(
        ufeel_copy_frame_bgra(&test.processor, output.data(), 8, 2, 2), UFEEL_STATUS_INVALID_FRAME
    );
}

TEST(
    WrapperBehaviorTest, EmotionApisConvertResultsAndReportEveryOutcome
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);

    test.backend->emotionStatus = DataProcessorStatus::InvalidFrame;
    EXPECT_EQ(ufeel_update_emotions(&test.processor), UFEEL_STATUS_INVALID_FRAME);
    EXPECT_EQ(
        ufeel_update_emotions_from_frame(&test.processor, &frame), UFEEL_STATUS_INVALID_FRAME
    );
    test.backend->emotionStatus = DataProcessorStatus::Ok;
    EXPECT_EQ(ufeel_update_emotions(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_update_emotions_from_frame(&test.processor, &frame), UFEEL_STATUS_OK);
    test.backend->emotions.status = EmotionStatus::FrameUnavailable;
    EXPECT_EQ(ufeel_update_emotions(&test.processor), UFEEL_STATUS_NO_EMOTIONS);

    auto* result = ufeel_create_emotions_result();
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_INVALID_FRAME);
    EXPECT_EQ(result->status, UFEEL_EMOTIONS_STATUS_FRAME_UNAVAILABLE);

    test.backend->emotions = {.status = EmotionStatus::Valid, .emotions = {{"joy", 0.75F}}};
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_OK);
    ASSERT_EQ(result->count, 1);
    EXPECT_STREQ(result->emotions[0].name, "joy");
    EXPECT_FLOAT_EQ(result->emotions[0].value, 0.75F);

    test.backend->emotions = {.status = EmotionStatus::FaceUnavailable};
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_NO_EMOTIONS);
    EXPECT_EQ(result->count, 0);
    EXPECT_EQ(result->emotions, nullptr);
    test.backend->emotions = {.status = EmotionStatus::Valid};
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_OK);
    EXPECT_EQ(result->count, 0);
    EXPECT_EQ(result->emotions, nullptr);
    ufeel_free_emotions_result(result);

    emotionCallbackValue() = {};
    ufeel_get_emotions_result_from_frame(&test.processor, nullptr, recordEmotionResult);
    EXPECT_EQ(emotionCallbackValue().status, UFEEL_EMOTIONS_STATUS_FRAME_UNAVAILABLE);

    test.backend->frameEmotions = {
        .status = EmotionStatus::Valid,
        .emotions = {{"calm", 0.4F}, {"joy", 0.8F}},
    };
    ufeel_get_emotions_result_from_frame(&test.processor, &frame, recordEmotionResult);
    EXPECT_EQ(emotionCallbackValue().status, UFEEL_EMOTIONS_STATUS_VALID);
    EXPECT_EQ(emotionCallbackValue().count, 2);
    EXPECT_EQ(emotionCallbackValue().firstName, "calm");
}

TEST(
    WrapperBehaviorTest, EmotionApisReportAFaceWithoutEmotion
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);
    test.backend->emotions = {.status = EmotionStatus::NoEmotion};
    test.backend->frameEmotions = {.status = EmotionStatus::NoEmotion};

    EXPECT_EQ(ufeel_update_emotions(&test.processor), UFEEL_STATUS_NO_EMOTIONS);
    auto* result = ufeel_create_emotions_result();
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_NO_EMOTIONS);
    EXPECT_EQ(result->status, UFEEL_EMOTIONS_STATUS_NO_EMOTION);
    EXPECT_EQ(result->count, 0);
    ufeel_free_emotions_result(result);

    emotionCallbackValue() = {};
    ufeel_get_emotions_result_from_frame(&test.processor, &frame, recordEmotionResult);
    EXPECT_EQ(emotionCallbackValue().status, UFEEL_EMOTIONS_STATUS_NO_EMOTION);
}

TEST(
    WrapperBehaviorTest, EmotionResultReportsPairAndStringAllocationFailures
)
{
    TestProcessor test;
    test.backend->emotions = {
        .status = EmotionStatus::Valid,
        .emotions = {{"calm", 0.4F}, {"joy", 0.8F}},
    };
    auto* result = ufeel_create_emotions_result();
    ASSERT_NE(result, nullptr);

    test.allocator.failEmotionPairs = true;
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(result->emotions, nullptr);
    EXPECT_EQ(result->count, 0);

    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);
    test.backend->frameEmotions = test.backend->emotions;
    emotionCallbackValue() = {};
    ufeel_get_emotions_result_from_frame(&test.processor, &frame, recordEmotionResult);
    EXPECT_EQ(emotionCallbackValue().status, UFEEL_EMOTIONS_STATUS_INTERNAL_ERROR);

    test.allocator.failEmotionPairs = false;
    test.allocator.failStringAt = 0;
    test.allocator.stringAllocations = 0;
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(result->emotions, nullptr);
    EXPECT_EQ(result->count, 0);

    test.allocator.failStringAt = 1;
    test.allocator.stringAllocations = 0;
    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, result), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(result->emotions, nullptr);
    EXPECT_EQ(result->count, 0);
    ufeel_free_emotions_result(result);
}

TEST(
    WrapperBehaviorTest, EyeTrackingApisMapCalibrationResultsAndCopyDiagnostics
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);

    test.backend->eyeTrackingStatus = DataProcessorStatus::InvalidFrame;
    EXPECT_EQ(ufeel_update_eye_tracking(&test.processor), UFEEL_STATUS_INVALID_FRAME);
    EXPECT_EQ(
        ufeel_update_eye_tracking_from_frame(&test.processor, &frame), UFEEL_STATUS_INVALID_FRAME
    );
    test.backend->eyeTrackingStatus = DataProcessorStatus::Ok;
    test.backend->eyeTracking.status = EyeTrackingStatus::Valid;
    EXPECT_EQ(ufeel_update_eye_tracking(&test.processor), UFEEL_STATUS_OK);
    test.backend->eyeTracking.status = EyeTrackingStatus::FaceUnavailable;
    EXPECT_EQ(ufeel_update_eye_tracking(&test.processor), UFEEL_STATUS_NO_EYE_TRACKING);

    UFeelEyeTrackingResult result{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_result(&test.processor, &result), UFEEL_STATUS_NO_EYE_TRACKING
    );
    EXPECT_EQ(result.status, UFEEL_EYE_TRACKING_STATUS_FACE_UNAVAILABLE);
    result.x = 0.3F;
    test.backend->eyeTracking = {
        .x = 0.2F,
        .y = 0.7F,
        .recordedX = 0.3F,
        .recordedY = 0.6F,
        .confidence = 0.9F,
        .directions = EyeTrackingLeft | EyeTrackingUp,
        .status = EyeTrackingStatus::Valid,
        .gazeX = -0.5F,
        .gazeY = 0.25F,
        .leftOpenness = 0.8F,
        .rightOpenness = 0.1F,
        .eyeState = EyeStateTracked | EyeStateRightClosed,
        .blinkCount = 3,
        .eyesClosedSeconds = 0.0F,
    };
    EXPECT_EQ(ufeel_get_eye_tracking_result(&test.processor, &result), UFEEL_STATUS_OK);
    EXPECT_FLOAT_EQ(result.x, 0.2F);
    EXPECT_FLOAT_EQ(result.recordedY, 0.6F);
    EXPECT_EQ(result.directions, EyeTrackingLeft | EyeTrackingUp);
    EXPECT_FLOAT_EQ(result.gazeX, -0.5F);
    EXPECT_FLOAT_EQ(result.gazeY, 0.25F);
    EXPECT_FLOAT_EQ(result.leftOpenness, 0.8F);
    EXPECT_FLOAT_EQ(result.rightOpenness, 0.1F);
    EXPECT_EQ(result.eyeState, UFEEL_EYE_STATE_TRACKED | UFEEL_EYE_STATE_RIGHT_CLOSED);
    EXPECT_EQ(result.blinkCount, 3U);

    EXPECT_EQ(ufeel_set_eye_tracking_head_weight(&test.processor, 0.5F), UFEEL_STATUS_OK);
    EXPECT_FLOAT_EQ(test.backend->headWeight, 0.5F);
    EXPECT_EQ(
        ufeel_set_eye_tracking_head_weight(&test.processor, 1.5F), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_FLOAT_EQ(test.backend->headWeight, 0.5F);

    EXPECT_EQ(ufeel_correct_eye_tracking_drift(&test.processor, 0.25F, 0.75F), UFEEL_STATUS_OK);
    EXPECT_FLOAT_EQ(test.backend->driftX, 0.25F);
    EXPECT_FLOAT_EQ(test.backend->driftY, 0.75F);
    test.backend->driftCorrected = false;
    EXPECT_EQ(
        ufeel_correct_eye_tracking_drift(&test.processor, 0.5F, 0.5F), UFEEL_STATUS_INVALID_STATE
    );
    EXPECT_EQ(
        ufeel_correct_eye_tracking_drift(&test.processor, 1.5F, 0.5F), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_FLOAT_EQ(test.backend->driftX, 0.5F);
    EXPECT_EQ(ufeel_reset_eye_tracking_drift_correction(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(test.backend->driftResets, 1);

    eyeTrackingCallbackValue() = {};
    ufeel_get_eye_tracking_result_from_frame(&test.processor, nullptr, recordEyeTrackingResult);
    EXPECT_EQ(eyeTrackingCallbackValue().status, UFEEL_EYE_TRACKING_STATUS_FRAME_UNAVAILABLE);
    ufeel_get_eye_tracking_result_from_frame(&test.processor, &frame, recordEyeTrackingResult);
    EXPECT_EQ(eyeTrackingCallbackValue().status, UFEEL_EYE_TRACKING_STATUS_VALID);
    EXPECT_FLOAT_EQ(eyeTrackingCallbackValue().x, 0.2F);

    EXPECT_EQ(ufeel_begin_eye_tracking_calibration(&test.processor), UFEEL_STATUS_OK);
    test.backend->eyeTrackingCalibrationTargetAccepted = false;
    EXPECT_EQ(
        ufeel_set_eye_tracking_calibration_target(&test.processor, 0.2F, 0.4F),
        UFEEL_STATUS_INVALID_STATE
    );
    test.backend->eyeTrackingCalibrationTargetAccepted = true;
    EXPECT_EQ(
        ufeel_set_eye_tracking_calibration_target(&test.processor, 0.2F, 0.4F), UFEEL_STATUS_OK
    );
    test.backend->eyeTrackingCalibrationFinished = false;
    EXPECT_EQ(
        ufeel_finish_eye_tracking_calibration(&test.processor),
        UFEEL_STATUS_EYE_TRACKING_CALIBRATION_FAILED
    );
    test.backend->eyeTrackingCalibrationFinished = true;
    EXPECT_EQ(ufeel_finish_eye_tracking_calibration(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_cancel_eye_tracking_calibration(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_clear_eye_tracking_calibration(&test.processor), UFEEL_STATUS_OK);

    UFeelEyeTrackingCalibrationProgress progress{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_progress(&test.processor, &progress), UFEEL_STATUS_OK
    );
    EXPECT_EQ(progress.samplesForCurrentTarget, 4);
    UFeelEyeTrackingCalibrationDiagnostics diagnostics{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_diagnostics(&test.processor, &diagnostics),
        UFEEL_STATUS_OK
    );
    EXPECT_EQ(diagnostics.invalidTargetCount, 2);
    EXPECT_EQ(diagnostics.meanErrorExceeded, 1);

    EXPECT_EQ(
        ufeel_save_eye_tracking_calibration_profile(&test.processor, "profile"), UFEEL_STATUS_OK
    );
    test.backend->eyeTrackingProfileSaved = false;
    EXPECT_EQ(
        ufeel_save_eye_tracking_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_EYE_TRACKING_PROFILE_FAILED
    );
    EXPECT_EQ(
        ufeel_load_eye_tracking_calibration_profile(&test.processor, "profile"), UFEEL_STATUS_OK
    );
    test.backend->eyeTrackingProfileLoaded = false;
    EXPECT_EQ(
        ufeel_load_eye_tracking_calibration_profile(&test.processor, "profile"),
        UFEEL_STATUS_EYE_TRACKING_PROFILE_FAILED
    );
}

TEST(
    WrapperBehaviorTest, SpeechAndHeartRateApisReturnBackendStatusesAndValues
)
{
    TestProcessor test;

    test.backend->speechStatus = DataProcessorStatus::InvalidFrame;
    EXPECT_EQ(ufeel_update_speech_to_text(&test.processor), UFEEL_STATUS_INVALID_FRAME);
    test.backend->speechStatus = DataProcessorStatus::Ok;
    EXPECT_EQ(ufeel_update_speech_to_text(&test.processor), UFEEL_STATUS_OK);
    test.backend->speech.status = SpeechToTextStatus::NoSpeech;
    EXPECT_EQ(ufeel_update_speech_to_text(&test.processor), UFEEL_STATUS_NO_SPEECH);
    EXPECT_EQ(ufeel_set_speech_to_text_enabled(&test.processor, -1), UFEEL_STATUS_OK);
    EXPECT_TRUE(test.backend->speechEnabled);
    EXPECT_EQ(ufeel_set_speech_to_text_enabled(&test.processor, 0), UFEEL_STATUS_OK);
    EXPECT_FALSE(test.backend->speechEnabled);

    auto* speech = ufeel_create_speech_to_text_result();
    ASSERT_NE(speech, nullptr);
    EXPECT_EQ(ufeel_get_speech_to_text_result(&test.processor, speech), UFEEL_STATUS_NO_SPEECH);
    EXPECT_STREQ(speech->speech, "recognized");
    test.backend->speech = {.status = SpeechToTextStatus::Valid, .text = ""};
    EXPECT_EQ(ufeel_get_speech_to_text_result(&test.processor, speech), UFEEL_STATUS_OK);
    ASSERT_NE(speech->speech, nullptr);
    EXPECT_STREQ(speech->speech, "");
    ufeel_free_speech_to_text_result(speech);

    test.backend->heartRateStatus = DataProcessorStatus::InvalidFrame;
    EXPECT_EQ(ufeel_update_heart_rate(&test.processor), UFEEL_STATUS_INVALID_FRAME);
    test.backend->heartRateStatus = DataProcessorStatus::Ok;
    test.backend->heartRate.status = HeartRateStatus::Valid;
    EXPECT_EQ(ufeel_update_heart_rate(&test.processor), UFEEL_STATUS_OK);
    test.backend->heartRate.status = HeartRateStatus::NoData;
    EXPECT_EQ(ufeel_update_heart_rate(&test.processor), UFEEL_STATUS_NO_HEARTRATE);

    UFeelHeartRateResult heartRate{};
    EXPECT_EQ(ufeel_get_heart_rate_result(&test.processor, &heartRate), UFEEL_STATUS_NO_HEARTRATE);
    EXPECT_EQ(heartRate.status, UFEEL_HEARTRATE_STATUS_NO_DATA);
    test.backend->heartRate = {.bpm = 73, .status = HeartRateStatus::Valid};
    EXPECT_EQ(ufeel_get_heart_rate_result(&test.processor, &heartRate), UFEEL_STATUS_OK);
    EXPECT_EQ(heartRate.bpm, 73U);
}

TEST(
    WrapperBehaviorTest, SpeechResultReportsStringAllocationFailure
)
{
    TestProcessor test;
    auto* speech = ufeel_create_speech_to_text_result();
    ASSERT_NE(speech, nullptr);

    test.allocator.failStringAt = 0;
    EXPECT_EQ(
        ufeel_get_speech_to_text_result(&test.processor, speech), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(speech->speech, nullptr);
    ufeel_free_speech_to_text_result(speech);
}

TEST(
    WrapperBehaviorTest, SpeechUtterancesAreDequeuedWithTheirWords
)
{
    TestProcessor test;
    test.backend->speechUtterances.push_back({
        .id = 7,
        .isFinal = true,
        .text = "boule de feu",
        .words =
            {{.text = "boule", .confidence = 0.8F, .startSeconds = 0.1F, .endSeconds = 0.4F},
             {.text = "[unk]", .confidence = 0.3F, .startSeconds = 0.4F, .endSeconds = 0.6F}},
        .peakLevel = 0.5F,
        .meanLevel = 0.2F,
        .timestampMilliseconds = 1234,
    });
    test.backend->speechUtterances.push_back({.id = 8, .text = "glace"});
    auto* utterance = ufeel_create_speech_utterance();
    ASSERT_NE(utterance, nullptr);

    ASSERT_EQ(ufeel_poll_speech_utterance(&test.processor, utterance), UFEEL_STATUS_OK);
    EXPECT_EQ(utterance->utteranceId, 7);
    EXPECT_EQ(utterance->isFinal, 1);
    EXPECT_STREQ(utterance->text, "boule de feu");
    ASSERT_EQ(utterance->wordCount, 2);
    EXPECT_STREQ(utterance->words[0].word, "boule");
    EXPECT_FLOAT_EQ(utterance->words[0].confidence, 0.8F);
    EXPECT_FLOAT_EQ(utterance->words[0].start, 0.1F);
    EXPECT_FLOAT_EQ(utterance->words[0].end, 0.4F);
    EXPECT_STREQ(utterance->words[1].word, "[unk]");
    EXPECT_FLOAT_EQ(utterance->peakLevel, 0.5F);
    EXPECT_FLOAT_EQ(utterance->meanLevel, 0.2F);
    EXPECT_EQ(utterance->timestampMilliseconds, 1234);

    ASSERT_EQ(ufeel_poll_speech_utterance(&test.processor, utterance), UFEEL_STATUS_OK);
    EXPECT_EQ(utterance->isFinal, 0);
    EXPECT_EQ(utterance->wordCount, 0);
    EXPECT_EQ(utterance->words, nullptr);

    EXPECT_EQ(ufeel_poll_speech_utterance(&test.processor, utterance), UFEEL_STATUS_NO_SPEECH);
    EXPECT_EQ(utterance->text, nullptr);
    test.backend->speechUtteranceStatus = DataProcessorStatus::UnsupportedFeature;
    EXPECT_EQ(
        ufeel_poll_speech_utterance(&test.processor, utterance), UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
    ufeel_free_speech_utterance(utterance);
    EXPECT_NO_THROW(ufeel_free_speech_utterance(nullptr));
}

TEST(
    WrapperBehaviorTest, SpeechUtteranceReportsAllocationFailures
)
{
    TestProcessor test;
    const SpeechUtterance event{.text = "feu", .words = {{.text = "feu"}, {.text = "glace"}}};
    auto* utterance = ufeel_create_speech_utterance();
    ASSERT_NE(utterance, nullptr);

    test.backend->speechUtterances = {event, event};
    test.allocator.failSpeechWords = true;
    EXPECT_EQ(ufeel_poll_speech_utterance(&test.processor, utterance), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(utterance->text, nullptr);
    EXPECT_EQ(utterance->words, nullptr);

    test.allocator.failSpeechWords = false;
    test.allocator.failStringAt = test.allocator.stringAllocations + 2;
    EXPECT_EQ(ufeel_poll_speech_utterance(&test.processor, utterance), UFEEL_STATUS_INTERNAL_ERROR);
    EXPECT_EQ(utterance->words, nullptr);
    EXPECT_EQ(utterance->wordCount, 0);
    ufeel_free_speech_utterance(utterance);

    EXPECT_EQ(ufeel_poll_speech_utterance(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_poll_speech_utterance(nullptr, nullptr), UFEEL_STATUS_INVALID_ARGUMENT);
}

TEST(
    WrapperBehaviorTest, SpeechEndpointerAndWordLookupReachTheBackend
)
{
    TestProcessor test;
    const UFeelSpeechEndpointer endpointer{
        .mode = UFEEL_SPEECH_ENDPOINTER_SHORT,
        .startMaxSeconds = 4.0F,
        .endSilenceSeconds = 0.25F,
        .maxSeconds = 10.0F,
    };

    EXPECT_EQ(ufeel_set_speech_endpointer(&test.processor, &endpointer), UFEEL_STATUS_OK);
    ASSERT_TRUE(test.backend->speechEndpointer.has_value());
    EXPECT_EQ(test.backend->speechEndpointer.value().mode, 1);
    EXPECT_FLOAT_EQ(test.backend->speechEndpointer.value().endSilenceSeconds, 0.25F);
    EXPECT_EQ(ufeel_set_speech_endpointer(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT);
    test.backend->speechEndpointerStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_EQ(
        ufeel_set_speech_endpointer(&test.processor, &endpointer), UFEEL_STATUS_INVALID_ARGUMENT
    );

    test.backend->knownSpeechWords = {"feu"};
    int32_t known = -1;
    EXPECT_EQ(ufeel_is_speech_word_known(&test.processor, "feu", &known), UFEEL_STATUS_OK);
    EXPECT_EQ(known, 1);
    EXPECT_EQ(ufeel_is_speech_word_known(&test.processor, "glace", &known), UFEEL_STATUS_OK);
    EXPECT_EQ(known, 0);
    known = -1;
    EXPECT_EQ(
        ufeel_is_speech_word_known(&test.processor, "", &known), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(known, 0);
    EXPECT_EQ(
        ufeel_is_speech_word_known(&test.processor, "feu", nullptr), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(ufeel_is_speech_word_known(nullptr, "feu", &known), UFEEL_STATUS_INVALID_PROCESSOR);

    test.backend->unsupportedFeatures = Speech;
    EXPECT_EQ(
        ufeel_set_speech_endpointer(&test.processor, &endpointer), UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
}

TEST(
    WrapperBehaviorTest, MicrophoneApisListAndSelectBackendMicrophones
)
{
    TestProcessor test;
    auto* microphones = ufeel_create_microphones_result();
    ASSERT_NE(microphones, nullptr);

    ASSERT_EQ(ufeel_get_microphones_result(&test.processor, microphones), UFEEL_STATUS_OK);
    ASSERT_EQ(microphones->count, 2);
    EXPECT_STREQ(microphones->microphones[0].id, "alsa_input.dmic");
    EXPECT_STREQ(microphones->microphones[0].name, "Digital Microphone");
    EXPECT_EQ(microphones->microphones[0].isDefault, 0);
    EXPECT_STREQ(microphones->microphones[1].id, "bluez_input.headset");
    EXPECT_STREQ(microphones->microphones[1].name, "Headset");
    EXPECT_EQ(microphones->microphones[1].isDefault, 1);

    test.backend->microphones.clear();
    EXPECT_EQ(ufeel_get_microphones_result(&test.processor, microphones), UFEEL_STATUS_OK);
    EXPECT_EQ(microphones->count, 0);
    EXPECT_EQ(microphones->microphones, nullptr);

    test.backend->microphonesStatus = DataProcessorStatus::UnsupportedFeature;
    EXPECT_EQ(
        ufeel_get_microphones_result(&test.processor, microphones), UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
    EXPECT_EQ(ufeel_set_microphone(&test.processor, nullptr), UFEEL_STATUS_UNSUPPORTED_FEATURE);
    int32_t changed = 1;
    EXPECT_EQ(
        ufeel_get_microphones_changed(&test.processor, &changed), UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
    EXPECT_EQ(changed, 0);
    ufeel_free_microphones_result(microphones);

    test.backend->microphonesStatus = DataProcessorStatus::Ok;
    test.backend->microphones = {{.id = "usb", .name = "USB"}};
    EXPECT_EQ(ufeel_set_microphone(&test.processor, "usb"), UFEEL_STATUS_OK);
    EXPECT_EQ(test.backend->selectedMicrophone, "usb");
    EXPECT_EQ(ufeel_set_microphone(&test.processor, "USB"), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(test.backend->selectedMicrophone, "usb");
    EXPECT_EQ(ufeel_set_microphone(&test.processor, nullptr), UFEEL_STATUS_OK);
    EXPECT_EQ(test.backend->selectedMicrophone, "");

    EXPECT_EQ(ufeel_get_microphones_changed(&test.processor, &changed), UFEEL_STATUS_OK);
    EXPECT_EQ(changed, 0);
    test.backend->microphonesChanged = true;
    EXPECT_EQ(ufeel_get_microphones_changed(&test.processor, &changed), UFEEL_STATUS_OK);
    EXPECT_EQ(changed, 1);
}

TEST(
    WrapperBehaviorTest, MicrophonesResultReportsAllocationFailures
)
{
    TestProcessor test;
    UFeelMicrophonesResult microphones{};

    test.allocator.failMicrophones = true;
    EXPECT_EQ(
        ufeel_get_microphones_result(&test.processor, &microphones), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(microphones.microphones, nullptr);
    EXPECT_EQ(microphones.count, 0);

    test.allocator.failMicrophones = false;
    test.allocator.failStringAt = 1;
    EXPECT_EQ(
        ufeel_get_microphones_result(&test.processor, &microphones), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(microphones.microphones, nullptr);
    EXPECT_EQ(microphones.count, 0);
}

TEST(
    WrapperBehaviorTest, ListsAndSelectsCameras
)
{
    TestProcessor test;
    std::unique_ptr<UFeelCamerasResult, decltype(&ufeel_free_cameras_result)> cameras(
        ufeel_create_cameras_result(), &ufeel_free_cameras_result
    );

    ASSERT_EQ(ufeel_get_cameras_result(&test.processor, cameras.get()), UFEEL_STATUS_OK);
    ASSERT_EQ(cameras->count, 2);
    EXPECT_STREQ(cameras->cameras[0].id, "/dev/v4l/by-id/usb-Webcam-video-index0");
    EXPECT_STREQ(cameras->cameras[1].name, "IR Camera");
    EXPECT_EQ(cameras->cameras[1].isInfrared, 1);
    EXPECT_EQ(cameras->cameras[0].isDefault, 1);
    EXPECT_EQ(cameras->cameras[1].isDefault, 0);

    EXPECT_EQ(
        ufeel_select_camera(&test.processor, "/dev/video2", 1280, 720, UFEEL_CAMERA_FORMAT_MJPG),
        UFEEL_STATUS_OK
    );
    EXPECT_EQ(test.backend->selectedCamera.path, "/dev/video2");
    EXPECT_EQ(test.backend->selectedCamera.format, CameraFormat::Mjpg);
    EXPECT_EQ(
        ufeel_select_camera(&test.processor, nullptr, 0, 0, 7), UFEEL_STATUS_INVALID_ARGUMENT
    );
    test.backend->selectCameraStatus = DataProcessorStatus::InvalidState;
    EXPECT_EQ(ufeel_select_camera(&test.processor, nullptr, 0, 0, 0), UFEEL_STATUS_INVALID_STATE);
    EXPECT_EQ(ufeel_get_cameras_result(nullptr, cameras.get()), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(cameras->count, 0);
}

TEST(
    WrapperBehaviorTest, ReportsCameraListAllocationFailures
)
{
    TestProcessor test;
    std::unique_ptr<UFeelCamerasResult, decltype(&ufeel_free_cameras_result)> cameras(
        ufeel_create_cameras_result(), &ufeel_free_cameras_result
    );

    test.allocator.failCameras = true;
    EXPECT_EQ(
        ufeel_get_cameras_result(&test.processor, cameras.get()), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(cameras->count, 0);

    test.allocator.failCameras = false;
    test.allocator.failStringAt = 1;
    EXPECT_EQ(
        ufeel_get_cameras_result(&test.processor, cameras.get()), UFEEL_STATUS_INTERNAL_ERROR
    );
    EXPECT_EQ(cameras->count, 0);
    EXPECT_EQ(cameras->cameras, nullptr);
}

TEST(
    WrapperBehaviorTest, ListsNoCamerasAndSelectsYuyv
)
{
    TestProcessor test;
    test.backend->cameraList.clear();
    UFeelCamerasResult cameras{};

    EXPECT_EQ(ufeel_get_cameras_result(&test.processor, &cameras), UFEEL_STATUS_OK);
    EXPECT_EQ(cameras.count, 0);
    EXPECT_EQ(ufeel_get_cameras_result(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(
        ufeel_select_camera(&test.processor, "", 0, 0, UFEEL_CAMERA_FORMAT_YUYV), UFEEL_STATUS_OK
    );
    EXPECT_EQ(test.backend->selectedCamera.format, CameraFormat::Yuyv);
    EXPECT_EQ(ufeel_select_camera(nullptr, "", 0, 0, 0), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_NO_THROW(ufeel_free_cameras_result(nullptr));
}

TEST(
    WrapperBehaviorTest, ReportsTheHeartRateVariability
)
{
    TestProcessor test;
    float rmssd = 0.0F;

    EXPECT_EQ(ufeel_get_heart_rate_variability(&test.processor, &rmssd), UFEEL_STATUS_NO_HEARTRATE);
    test.backend->variability = 38.5;
    EXPECT_EQ(ufeel_get_heart_rate_variability(&test.processor, &rmssd), UFEEL_STATUS_OK);
    EXPECT_FLOAT_EQ(rmssd, 38.5F);
    EXPECT_EQ(
        ufeel_get_heart_rate_variability(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT
    );
}

TEST(
    WrapperBehaviorTest, ReportsTheFeaturesMissingFromTheBuild
)
{
    TestProcessor test;
    test.backend->unsupportedFeatures = Emotions | EyeTracking | Speech | HeartRate;
    UFeelEmotionsResult emotions{};
    UFeelEyeTrackingResult eyeTracking{};
    UFeelSpeechToTextResult speech{};
    UFeelHeartRateResult heartRate{};

    EXPECT_EQ(ufeel_get_emotions_result(&test.processor, &emotions), UFEEL_STATUS_NO_EMOTIONS);
    EXPECT_EQ(emotions.status, UFEEL_EMOTIONS_STATUS_UNSUPPORTED_FEATURE);
    EXPECT_EQ(
        ufeel_get_eye_tracking_result(&test.processor, &eyeTracking), UFEEL_STATUS_NO_EYE_TRACKING
    );
    EXPECT_EQ(eyeTracking.status, UFEEL_EYE_TRACKING_STATUS_UNSUPPORTED_FEATURE);
    EXPECT_EQ(ufeel_get_speech_to_text_result(&test.processor, &speech), UFEEL_STATUS_NO_SPEECH);
    EXPECT_EQ(speech.status, UFEEL_SPEECH_STATUS_UNSUPPORTED_FEATURE);
    EXPECT_EQ(ufeel_get_heart_rate_result(&test.processor, &heartRate), UFEEL_STATUS_NO_HEARTRATE);
    EXPECT_EQ(heartRate.status, UFEEL_HEARTRATE_STATUS_UNSUPPORTED_FEATURE);
}
