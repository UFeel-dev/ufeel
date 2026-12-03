#include "opencv2/core/mat.hpp"
#include "opencv2/imgcodecs.hpp"
#include "ufeel.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <span>
#include <string>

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
                                 UFEEL_DETECTION_SPEECH_TO_TEXT | UFEEL_DETECTION_HEART_RATE;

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
