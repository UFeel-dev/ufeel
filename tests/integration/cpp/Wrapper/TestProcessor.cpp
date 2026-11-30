#include "ufeel.h"

#include <array>
#include <cstdint>
#include <gtest/gtest.h>

#ifndef UFEEL_TEST_MODEL_DIR
#define UFEEL_TEST_MODEL_DIR ""
#endif // UFEEL_TEST_MODEL_DIR

TEST(
    ProcessorApiTest, CreateRejectsMissingPaths
)
{
    EXPECT_EQ(ufeel_create(nullptr, "speech"), nullptr);
    EXPECT_EQ(ufeel_create("", "speech"), nullptr);
}

TEST(
    ProcessorApiTest, CreateWithoutSpeechModelReportsSpeechUnsupported
)
{
    for (const char* speechModel : {static_cast<const char*>(nullptr), ""})
    {
        UFeelProcessor* processor = ufeel_create(UFEEL_TEST_MODEL_DIR, speechModel);
        ASSERT_NE(processor, nullptr);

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
    EXPECT_EQ(ufeel_create("missing-model-directory", "missing-speech-model"), nullptr);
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
