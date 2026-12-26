#include "opencv2/core/mat.hpp"
#include "opencv2/imgcodecs.hpp"
#include "ufeel.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <span>
#include <string>
#include <vector>

#ifndef UFEEL_TEST_MODEL_DIR
#define UFEEL_TEST_MODEL_DIR ""
#endif // UFEEL_TEST_MODEL_DIR
#ifndef UFEEL_TEST_SPEECH_MODEL_DIR
#define UFEEL_TEST_SPEECH_MODEL_DIR ""
#endif // UFEEL_TEST_SPEECH_MODEL_DIR
#ifndef UFEEL_TEST_VERSION
#define UFEEL_TEST_VERSION ""
#endif // UFEEL_TEST_VERSION
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif // RESOURCES_DIR_PATH

namespace
{

constexpr int32_t kAllFeatures = UFEEL_DETECTION_EMOTIONS | UFEEL_DETECTION_EYE_TRACKING |
                                 UFEEL_DETECTION_SPEECH_TO_TEXT | UFEEL_DETECTION_HEART_RATE |
                                 UFEEL_DETECTION_HAND_TRACKING | UFEEL_DETECTION_BODY_TRACKING |
                                 UFEEL_DETECTION_FACE_RECOGNITION;

auto externalSource() -> UFeelFrameSource
{
    return {
        .kind = UFEEL_FRAME_SOURCE_EXTERNAL, .cameraIndex = 0, .utf8VideoPath = nullptr, .loop = 0};
}

auto supportedFeatures(
    UFeelProcessor* processor
) -> int32_t
{
    int32_t features = -1;
    EXPECT_EQ(ufeel_get_supported_features(processor, &features), UFEEL_STATUS_OK);
    return features;
}

} // namespace

TEST(
    ProcessorApiTest, VersionMatchesTheVersionFile
)
{
    EXPECT_EQ(std::string(ufeel_get_version()), UFEEL_TEST_VERSION);
}

TEST(
    ProcessorApiTest, CreateRejectsMissingPaths
)
{
    EXPECT_EQ(ufeel_create(nullptr, "speech", nullptr), nullptr);
    EXPECT_EQ(ufeel_create("", "speech", nullptr), nullptr);
}

TEST(
    ProcessorApiTest, CreateRejectsInvalidFrameSources
)
{
    const UFeelFrameSource unknownKind{
        .kind = 7, .cameraIndex = 0, .utf8VideoPath = nullptr, .loop = 0};
    const UFeelFrameSource negativeCamera{
        .kind = UFEEL_FRAME_SOURCE_CAMERA, .cameraIndex = -1, .utf8VideoPath = nullptr, .loop = 0};
    const UFeelFrameSource videoWithoutPath{
        .kind = UFEEL_FRAME_SOURCE_VIDEO_FILE, .cameraIndex = 0, .utf8VideoPath = "", .loop = 1};
    const UFeelFrameSource missingVideo{
        .kind = UFEEL_FRAME_SOURCE_VIDEO_FILE,
        .cameraIndex = 0,
        .utf8VideoPath = "missing-video.avi",
        .loop = 1};

    for (const auto* source : {&unknownKind, &negativeCamera, &videoWithoutPath, &missingVideo})
    {
        EXPECT_EQ(ufeel_create(UFEEL_TEST_MODEL_DIR, nullptr, source), nullptr);
    }
}

TEST(
    ProcessorApiTest, ExternalFramesReportScoresAndTheFaceBox
)
{
    const auto source = externalSource();
    UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, nullptr, &source);
    ASSERT_NE(processor, nullptr);

    EXPECT_EQ(ufeel_update_frame(processor), UFEEL_STATUS_INVALID_FRAME);

    const cv::Mat image =
        cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png", cv::IMREAD_COLOR);
    ASSERT_FALSE(image.empty());
    const UFeelFrame frame{
        .data = image.data,
        .width = image.cols,
        .height = image.rows,
        .channels = image.channels(),
        .stride = static_cast<int32_t>(image.step),
        .dataSize = static_cast<uint64_t>(image.step * image.rows),
    };
    ASSERT_EQ(ufeel_set_frame(processor, &frame), UFEEL_STATUS_OK);
    ASSERT_EQ(
        ufeel_update_from_current_frame(processor, UFEEL_DETECTION_EMOTIONS), UFEEL_STATUS_OK
    );

    UFeelEmotionsResult* result = ufeel_create_emotions_result();
    ASSERT_EQ(ufeel_get_emotions_result(processor, result), UFEEL_STATUS_OK);
    EXPECT_EQ(result->status, UFEEL_EMOTIONS_STATUS_VALID);
    EXPECT_EQ(result->hasFace, 1);
    EXPECT_GT(result->face.width, 0.0F);
    EXPECT_LE(result->face.x + result->face.width, 1.0F);
    ASSERT_GT(result->scoreCount, 0);
    float total = 0.0F;
    for (const auto& score :
         std::span(result->scores, static_cast<std::size_t>(result->scoreCount)))
    {
        EXPECT_NE(score.name, nullptr);
        total += score.value;
    }
    EXPECT_NEAR(total, 1.0F, 0.01F);
    EXPECT_EQ(result->affect.source, UFEEL_AFFECT_SOURCE_MODEL);
    EXPECT_GT(result->affect.valence, 0.0F);

    ufeel_free_emotions_result(result);
    ufeel_destroy(processor);
}

TEST(
    ProcessorApiTest, SpeechSettingsFollowTheSpeechModel
)
{
    const auto source = externalSource();
    UFeelProcessor* processor =
        ufeel_create(UFEEL_TEST_MODEL_DIR, UFEEL_TEST_SPEECH_MODEL_DIR, &source);
    ASSERT_NE(processor, nullptr);

    EXPECT_EQ(supportedFeatures(processor), kAllFeatures);
    const std::array<const char*, 2> phrases{"turn on the light", "open the door"};
    EXPECT_EQ(ufeel_set_speech_vocabulary(processor, phrases.data(), 2), UFEEL_STATUS_OK);
    const std::array<const char*, 1> unknown{"qxzvwk"};
    EXPECT_EQ(
        ufeel_set_speech_vocabulary(processor, unknown.data(), 1), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(ufeel_set_speech_vocabulary(processor, nullptr, 0), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_speech_vocabulary(processor, nullptr, 1), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(
        ufeel_set_speech_vocabulary(processor, phrases.data(), -1), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(ufeel_set_speech_clear_delay(processor, 500), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_speech_clear_delay(processor, -1), UFEEL_STATUS_INVALID_ARGUMENT);

    EXPECT_EQ(
        ufeel_set_speech_model(processor, UFEEL_TEST_FRENCH_SPEECH_MODEL_DIR), UFEEL_STATUS_OK
    );
    const std::array<const char*, 1> french{"ouvre la porte"};
    EXPECT_EQ(ufeel_set_speech_vocabulary(processor, french.data(), 1), UFEEL_STATUS_OK);
    EXPECT_EQ(
        ufeel_set_speech_model(processor, "missing-speech-model"), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(ufeel_set_speech_model(processor, ""), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_set_speech_model(processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT);

    ufeel_destroy(processor);
}

TEST(
    ProcessorApiTest, CreateWithoutSpeechModelReportsSpeechUnsupported
)
{
    for (const char* speechModel : {static_cast<const char*>(nullptr), ""})
    {
        const auto source = externalSource();
        UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, speechModel, &source);
        ASSERT_NE(processor, nullptr);

        EXPECT_EQ(supportedFeatures(processor), kAllFeatures & ~UFEEL_DETECTION_SPEECH_TO_TEXT);
        const std::array<const char*, 1> phrases{"turn on the light"};
        EXPECT_EQ(
            ufeel_set_speech_vocabulary(processor, phrases.data(), 1),
            UFEEL_STATUS_UNSUPPORTED_FEATURE
        );
        EXPECT_EQ(ufeel_set_speech_clear_delay(processor, 500), UFEEL_STATUS_UNSUPPORTED_FEATURE);
        EXPECT_EQ(
            ufeel_set_speech_model(processor, UFEEL_TEST_SPEECH_MODEL_DIR),
            UFEEL_STATUS_UNSUPPORTED_FEATURE
        );

        EXPECT_EQ(ufeel_update(processor, 1 << 2), UFEEL_STATUS_UNSUPPORTED_FEATURE);
        EXPECT_EQ(ufeel_update_speech_to_text(processor), UFEEL_STATUS_UNSUPPORTED_FEATURE);
        EXPECT_EQ(ufeel_set_speech_to_text_enabled(processor, 1), UFEEL_STATUS_OK);
        EXPECT_EQ(ufeel_update_speech_to_text(processor), UFEEL_STATUS_UNSUPPORTED_FEATURE);
        int32_t changed = 1;
        EXPECT_EQ(
            ufeel_get_microphones_changed(processor, &changed), UFEEL_STATUS_UNSUPPORTED_FEATURE
        );
        EXPECT_EQ(changed, 0);

        ufeel_destroy(processor);
    }
}

TEST(
    ProcessorApiTest, CreateReturnsNullWhenModelConfigurationCannotBeLoaded
)
{
    EXPECT_EQ(ufeel_create("missing-model-directory", "missing-speech-model", nullptr), nullptr);
    EXPECT_STRNE(ufeel_get_create_error(), "");
}

TEST(
    ProcessorApiTest, NullProcessorOperationsReturnSafeResults
)
{
    EXPECT_EQ(ufeel_update(nullptr, 0), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_update_from_frame(nullptr, 0, nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_update_frame(nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_update_from_current_frame(nullptr, 0), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_set_frame(nullptr, nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_get_frame(nullptr), nullptr);
    EXPECT_EQ(ufeel_get_frame_info(nullptr, nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_copy_frame(nullptr, nullptr, 0), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_copy_frame_bgra(nullptr, nullptr, 0, 0, 0), UFEEL_STATUS_INVALID_PROCESSOR);
    int32_t features = 0;
    EXPECT_EQ(ufeel_get_supported_features(nullptr, &features), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_set_speech_vocabulary(nullptr, nullptr, 0), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_set_speech_clear_delay(nullptr, 0), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_set_speech_model(nullptr, nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
}

TEST(
    ProcessorApiTest, FrameReleaseAcceptsNull
)
{
    EXPECT_NO_THROW(ufeel_free_frame(nullptr));
}

TEST(
    ProcessorApiTest, FrameInfoValidatesOutput
)
{
    auto* processor = reinterpret_cast<UFeelProcessor*>(1);

    EXPECT_EQ(ufeel_get_frame_info(processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT);
}

TEST(
    ProcessorApiTest, RejectsInvalidFrameCopyArguments
)
{
    auto* processor = reinterpret_cast<UFeelProcessor*>(1);
    std::array<std::uint8_t, 4> destination{};

    EXPECT_EQ(ufeel_copy_frame(processor, nullptr, 4), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_copy_frame(processor, destination.data(), 0), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_copy_frame_bgra(processor, nullptr, 4, 1, 1), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(
        ufeel_copy_frame_bgra(processor, destination.data(), 3, 1, 1), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(
        ufeel_copy_frame_bgra(processor, destination.data(), 4, 0, 1), UFEEL_STATUS_INVALID_ARGUMENT
    );
}

namespace
{

struct LoadedImage
{
    cv::Mat image;
    UFeelFrame frame{};
};

auto loadImage(
    const std::string& name
) -> LoadedImage
{
    LoadedImage loaded{
        .image = cv::imread(std::string(RESOURCES_DIR_PATH) + "/" + name, cv::IMREAD_COLOR)};
    loaded.frame = {
        .data = loaded.image.data,
        .width = loaded.image.cols,
        .height = loaded.image.rows,
        .channels = loaded.image.channels(),
        .stride = static_cast<int32_t>(loaded.image.step),
        .dataSize = static_cast<uint64_t>(loaded.image.step * loaded.image.rows),
    };
    return loaded;
}

auto loadAstronaut() -> LoadedImage
{
    return loadImage("astronaut.png");
}

auto previewStatus() -> int32_t&
{
    static int32_t status = -1;
    return status;
}

} // namespace

TEST(
    ProcessorApiTest, ExternalSourceHasNoFrameToCaptureOrCameraToSelect
)
{
    const auto source = externalSource();
    UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, nullptr, &source);
    ASSERT_NE(processor, nullptr);

    EXPECT_EQ(ufeel_update_emotions(processor), UFEEL_STATUS_INVALID_FRAME);
    EXPECT_EQ(ufeel_update_eye_tracking(processor), UFEEL_STATUS_INVALID_FRAME);
    EXPECT_EQ(ufeel_get_frame(processor), nullptr);
    EXPECT_EQ(ufeel_select_camera(processor, nullptr, 0, 0, 0), UFEEL_STATUS_INVALID_STATE);
    UFeelCamerasResult* cameras = ufeel_create_cameras_result();
    EXPECT_EQ(ufeel_get_cameras_result(processor, cameras), UFEEL_STATUS_OK);
    EXPECT_GE(cameras->count, 0);
    for (const auto& camera : std::span(cameras->cameras, static_cast<std::size_t>(cameras->count)))
    {
        EXPECT_EQ(camera.isDefault, 0);
    }

    ufeel_free_cameras_result(cameras);
    ufeel_destroy(processor);
}

TEST(
    ProcessorApiTest, FeatureCallsReachTheRealDetectors
)
{
    const auto source = externalSource();
    UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, nullptr, &source);
    ASSERT_NE(processor, nullptr);
    const auto loaded = loadAstronaut();
    ASSERT_FALSE(loaded.image.empty());

    EXPECT_EQ(ufeel_update_emotions_from_frame(processor, &loaded.frame), UFEEL_STATUS_OK);
    UFeelEmotionsResult* emotions = ufeel_create_emotions_result();
    EXPECT_EQ(ufeel_get_emotions_result(processor, emotions), UFEEL_STATUS_OK);
    EXPECT_EQ(emotions->status, UFEEL_EMOTIONS_STATUS_VALID);
    ufeel_free_emotions_result(emotions);

    previewStatus() = -1;
    ufeel_get_emotions_result_from_frame(
        processor, &loaded.frame, [](UFeelEmotionsResult* result) -> void {
            previewStatus() = result->status;
        }
    );
    EXPECT_EQ(previewStatus(), UFEEL_EMOTIONS_STATUS_VALID);

    EXPECT_EQ(
        ufeel_update_eye_tracking_from_frame(processor, &loaded.frame), UFEEL_STATUS_NO_EYE_TRACKING
    );
    UFeelEyeTrackingResult* eyeTracking = ufeel_create_eye_tracking_result();
    EXPECT_EQ(ufeel_get_eye_tracking_result(processor, eyeTracking), UFEEL_STATUS_NO_EYE_TRACKING);
    EXPECT_EQ(eyeTracking->status, UFEEL_EYE_TRACKING_STATUS_NOT_CALIBRATED);
    ufeel_free_eye_tracking_result(eyeTracking);

    previewStatus() = -1;
    ufeel_get_eye_tracking_result_from_frame(
        processor, &loaded.frame, [](UFeelEyeTrackingResult* result) -> void {
            previewStatus() = result->status;
        }
    );
    EXPECT_EQ(previewStatus(), UFEEL_EYE_TRACKING_STATUS_NOT_CALIBRATED);

    UFeelFrame* frame = ufeel_get_frame(processor);
    ASSERT_NE(frame, nullptr);
    EXPECT_EQ(frame->width, loaded.image.cols);
    EXPECT_EQ(frame->height, loaded.image.rows);
    ufeel_free_frame(frame);

    EXPECT_EQ(ufeel_update_heart_rate(processor), UFEEL_STATUS_NO_HEARTRATE);
    UFeelHeartRateResult* heartRate = ufeel_create_heart_rate_result();
    EXPECT_EQ(ufeel_get_heart_rate_result(processor, heartRate), UFEEL_STATUS_NO_HEARTRATE);
    EXPECT_EQ(heartRate->status, UFEEL_HEARTRATE_STATUS_NO_DATA);
    ufeel_free_heart_rate_result(heartRate);
    float variability = -1.0F;
    EXPECT_EQ(ufeel_get_heart_rate_variability(processor, &variability), UFEEL_STATUS_NO_HEARTRATE);
    EXPECT_EQ(ufeel_set_heart_rate_pairing_code(processor, "1234"), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_heart_rate_pairing_code(processor, "12:34"), UFEEL_STATUS_INVALID_ARGUMENT);

    ufeel_destroy(processor);
}

TEST(
    ProcessorApiTest, HandTrackingFindsTheFixtureHand
)
{
    const auto source = externalSource();
    UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, nullptr, &source);
    ASSERT_NE(processor, nullptr);
    const auto hand = loadImage("hand.jpg");
    const auto astronaut = loadAstronaut();
    ASSERT_FALSE(hand.image.empty());

    EXPECT_EQ(ufeel_set_hand_tracking_max_hands(processor, 1), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_update_hand_tracking_from_frame(processor, &hand.frame), UFEEL_STATUS_OK);
    UFeelHandTrackingResult* result = ufeel_create_hand_tracking_result();
    EXPECT_EQ(ufeel_get_hand_tracking_result(processor, result), UFEEL_STATUS_OK);
    EXPECT_EQ(result->status, UFEEL_HAND_TRACKING_STATUS_VALID);
    ASSERT_EQ(result->count, 1);
    EXPECT_EQ(result->hands[0].handedness, UFEEL_HANDEDNESS_LEFT);
    EXPECT_NEAR(result->hands[0].landmarks[0].x, 0.456F, 0.02F);

    EXPECT_EQ(
        ufeel_update_hand_tracking_from_frame(processor, &astronaut.frame),
        UFEEL_STATUS_NO_HAND_TRACKING
    );
    EXPECT_EQ(ufeel_get_hand_tracking_result(processor, result), UFEEL_STATUS_NO_HAND_TRACKING);
    EXPECT_EQ(result->status, UFEEL_HAND_TRACKING_STATUS_HAND_UNAVAILABLE);
    EXPECT_EQ(result->count, 0);

    ufeel_free_hand_tracking_result(result);
    ufeel_destroy(processor);
}

TEST(
    ProcessorApiTest, BodyTrackingFindsTheAstronaut
)
{
    const auto source = externalSource();
    UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, nullptr, &source);
    ASSERT_NE(processor, nullptr);
    const auto astronaut = loadAstronaut();
    std::vector<std::uint8_t> black(std::size_t{320} * 240 * 3);
    const UFeelFrame blackFrame{
        .data = black.data(),
        .width = 320,
        .height = 240,
        .channels = 3,
        .stride = 960,
        .dataSize = black.size(),
    };

    EXPECT_EQ(ufeel_update_body_tracking_from_frame(processor, &astronaut.frame), UFEEL_STATUS_OK);
    UFeelBodyTrackingResult* result = ufeel_create_body_tracking_result();
    EXPECT_EQ(ufeel_get_body_tracking_result(processor, result), UFEEL_STATUS_OK);
    EXPECT_EQ(result->status, UFEEL_BODY_TRACKING_STATUS_VALID);
    EXPECT_NEAR(result->body.landmarks[0].x, 0.44F, 0.04F);
    EXPECT_NEAR(result->body.positionX, 0.59F, 0.04F);

    EXPECT_EQ(
        ufeel_update_body_tracking_from_frame(processor, &blackFrame), UFEEL_STATUS_NO_BODY_TRACKING
    );
    EXPECT_EQ(ufeel_get_body_tracking_result(processor, result), UFEEL_STATUS_NO_BODY_TRACKING);
    EXPECT_EQ(result->status, UFEEL_BODY_TRACKING_STATUS_BODY_UNAVAILABLE);
    EXPECT_FLOAT_EQ(result->body.presence, 0.0F);

    ufeel_free_body_tracking_result(result);
    ufeel_destroy(processor);
}

TEST(
    ProcessorApiTest, CalibrationCallsReachTheRealDetectors
)
{
    const auto source = externalSource();
    UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, nullptr, &source);
    ASSERT_NE(processor, nullptr);
    const std::string missingProfile = "missing-directory/profile.txt";

    EXPECT_EQ(ufeel_begin_eye_tracking_calibration(processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_eye_tracking_calibration_target(processor, 0.5F, 0.5F), UFEEL_STATUS_OK);
    UFeelEyeTrackingCalibrationProgress eyeProgress{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_progress(processor, &eyeProgress), UFEEL_STATUS_OK
    );
    EXPECT_EQ(eyeProgress.targetCount, 1);
    EXPECT_EQ(
        ufeel_finish_eye_tracking_calibration(processor),
        UFEEL_STATUS_EYE_TRACKING_CALIBRATION_FAILED
    );
    UFeelEyeTrackingCalibrationDiagnostics eyeDiagnostics{};
    EXPECT_EQ(
        ufeel_get_eye_tracking_calibration_diagnostics(processor, &eyeDiagnostics), UFEEL_STATUS_OK
    );
    EXPECT_NE(eyeDiagnostics.failureReason, 0);
    EXPECT_EQ(ufeel_cancel_eye_tracking_calibration(processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_eye_tracking_head_weight(processor, 0.5F), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_correct_eye_tracking_drift(processor, 0.5F, 0.5F), UFEEL_STATUS_INVALID_STATE);
    EXPECT_EQ(ufeel_reset_eye_tracking_drift_correction(processor), UFEEL_STATUS_OK);
    EXPECT_EQ(
        ufeel_save_eye_tracking_calibration_profile(processor, missingProfile.c_str()),
        UFEEL_STATUS_EYE_TRACKING_PROFILE_FAILED
    );
    EXPECT_EQ(
        ufeel_load_eye_tracking_calibration_profile(processor, missingProfile.c_str()),
        UFEEL_STATUS_EYE_TRACKING_PROFILE_FAILED
    );

    EXPECT_EQ(ufeel_begin_emotion_calibration(processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_set_emotion_calibration_target(processor, "Happy"), UFEEL_STATUS_OK);
    UFeelEmotionCalibrationProgress emotionProgress{};
    EXPECT_EQ(ufeel_get_emotion_calibration_progress(processor, &emotionProgress), UFEEL_STATUS_OK);
    EXPECT_GT(emotionProgress.targetCount, 0);
    EXPECT_EQ(ufeel_finish_emotion_calibration(processor), UFEEL_STATUS_EMOTION_CALIBRATION_FAILED);
    UFeelEmotionCalibrationDiagnostics emotionDiagnostics{};
    EXPECT_EQ(
        ufeel_get_emotion_calibration_diagnostics(processor, &emotionDiagnostics), UFEEL_STATUS_OK
    );
    EXPECT_NE(emotionDiagnostics.failureReason, 0);
    EXPECT_EQ(ufeel_cancel_emotion_calibration(processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_clear_emotion_calibration(processor), UFEEL_STATUS_OK);
    EXPECT_EQ(
        ufeel_save_emotion_calibration_profile(processor, missingProfile.c_str()),
        UFEEL_STATUS_EMOTION_PROFILE_FAILED
    );
    EXPECT_EQ(
        ufeel_load_emotion_calibration_profile(processor, missingProfile.c_str()),
        UFEEL_STATUS_EMOTION_PROFILE_FAILED
    );

    ufeel_destroy(processor);
}

TEST(
    ProcessorApiTest, SpeechCallsReachTheRealRecognizer
)
{
    const auto source = externalSource();
    UFeelProcessor* processor =
        ufeel_create(UFEEL_TEST_MODEL_DIR, UFEEL_TEST_SPEECH_MODEL_DIR, &source);
    ASSERT_NE(processor, nullptr);

    const UFeelSpeechEndpointer endpointer{
        .mode = UFEEL_SPEECH_ENDPOINTER_SHORT,
        .startMaxSeconds = 5.0F,
        .endSilenceSeconds = 0.5F,
        .maxSeconds = 20.0F,
    };
    EXPECT_EQ(ufeel_set_speech_endpointer(processor, &endpointer), UFEEL_STATUS_OK);
    UFeelSpeechUtterance* utterance = ufeel_create_speech_utterance();
    EXPECT_EQ(ufeel_poll_speech_utterance(processor, utterance), UFEEL_STATUS_NO_SPEECH);
    ufeel_free_speech_utterance(utterance);
    int32_t known = 0;
    EXPECT_EQ(ufeel_is_speech_word_known(processor, "light", &known), UFEEL_STATUS_OK);
    EXPECT_EQ(known, 1);
    EXPECT_EQ(ufeel_is_speech_word_known(processor, "qxzvwk", &known), UFEEL_STATUS_OK);
    EXPECT_EQ(known, 0);
    UFeelSpeechToTextResult* speech = ufeel_create_speech_to_text_result();
    EXPECT_EQ(ufeel_get_speech_to_text_result(processor, speech), UFEEL_STATUS_NO_SPEECH);
    EXPECT_EQ(speech->status, UFEEL_SPEECH_STATUS_DISABLED);
    ufeel_free_speech_to_text_result(speech);

    ufeel_destroy(processor);
}
