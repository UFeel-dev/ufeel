#include "ufeel.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <memory>
#include <string>

#ifdef _WIN32
#include <filesystem>
#include <type_traits>
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#ifndef UFEEL_TEST_WRAPPER_PATH
#define UFEEL_TEST_WRAPPER_PATH ""
#endif // UFEEL_TEST_WRAPPER_PATH
#ifndef UFEEL_TEST_MODEL_DIR
#define UFEEL_TEST_MODEL_DIR ""
#endif // UFEEL_TEST_MODEL_DIR
#ifndef UFEEL_TEST_SPEECH_MODEL_DIR
#define UFEEL_TEST_SPEECH_MODEL_DIR ""
#endif // UFEEL_TEST_SPEECH_MODEL_DIR
#ifndef UFEEL_ENABLE_EMOTIONS
#define UFEEL_ENABLE_EMOTIONS 0
#endif // UFEEL_ENABLE_EMOTIONS
#ifndef UFEEL_ENABLE_EYE_TRACKING
#define UFEEL_ENABLE_EYE_TRACKING 0
#endif // UFEEL_ENABLE_EYE_TRACKING
#ifndef UFEEL_ENABLE_SPEECH_TO_TEXT
#define UFEEL_ENABLE_SPEECH_TO_TEXT 0
#endif // UFEEL_ENABLE_SPEECH_TO_TEXT
#ifndef UFEEL_ENABLE_HEART_RATE
#define UFEEL_ENABLE_HEART_RATE 0
#endif // UFEEL_ENABLE_HEART_RATE
#ifndef UFEEL_ENABLE_HAND_TRACKING
#define UFEEL_ENABLE_HAND_TRACKING 0
#endif // UFEEL_ENABLE_HAND_TRACKING
#ifndef UFEEL_ENABLE_BODY_TRACKING
#define UFEEL_ENABLE_BODY_TRACKING 0
#endif // UFEEL_ENABLE_BODY_TRACKING
#ifndef UFEEL_ENABLE_FACE_RECOGNITION
#define UFEEL_ENABLE_FACE_RECOGNITION 0
#endif // UFEEL_ENABLE_FACE_RECOGNITION

namespace
{

constexpr std::array kExportedFunctions{
    "ufeel_begin_emotion_calibration",
    "ufeel_begin_eye_tracking_calibration",
    "ufeel_cancel_emotion_calibration",
    "ufeel_cancel_eye_tracking_calibration",
    "ufeel_clear_emotion_calibration",
    "ufeel_clear_eye_tracking_calibration",
    "ufeel_copy_frame",
    "ufeel_copy_frame_bgra",
    "ufeel_correct_eye_tracking_drift",
    "ufeel_create",
    "ufeel_create_body_tracking_result",
    "ufeel_create_emotions_result",
    "ufeel_create_eye_tracking_result",
    "ufeel_create_hand_tracking_result",
    "ufeel_create_heart_rate_result",
    "ufeel_create_microphones_result",
    "ufeel_create_speech_to_text_result",
    "ufeel_create_speech_utterance",
    "ufeel_destroy",
    "ufeel_finish_emotion_calibration",
    "ufeel_finish_eye_tracking_calibration",
    "ufeel_free_body_tracking_result",
    "ufeel_free_emotions_result",
    "ufeel_free_eye_tracking_result",
    "ufeel_free_frame",
    "ufeel_free_hand_tracking_result",
    "ufeel_free_heart_rate_result",
    "ufeel_free_microphones_result",
    "ufeel_free_speech_to_text_result",
    "ufeel_free_speech_utterance",
    "ufeel_get_body_tracking_result",
    "ufeel_get_emotion_calibration_diagnostics",
    "ufeel_get_emotion_calibration_progress",
    "ufeel_get_emotions_result",
    "ufeel_get_emotions_result_from_frame",
    "ufeel_get_eye_tracking_calibration_diagnostics",
    "ufeel_get_eye_tracking_calibration_progress",
    "ufeel_get_eye_tracking_result",
    "ufeel_get_eye_tracking_result_from_frame",
    "ufeel_get_frame",
    "ufeel_get_frame_info",
    "ufeel_get_hand_tracking_result",
    "ufeel_get_heart_rate_result",
    "ufeel_get_microphones_changed",
    "ufeel_get_microphones_result",
    "ufeel_get_speech_to_text_result",
    "ufeel_get_supported_features",
    "ufeel_get_version",
    "ufeel_is_speech_word_known",
    "ufeel_load_emotion_calibration_profile",
    "ufeel_load_eye_tracking_calibration_profile",
    "ufeel_poll_speech_utterance",
    "ufeel_reset_eye_tracking_drift_correction",
    "ufeel_save_emotion_calibration_profile",
    "ufeel_save_eye_tracking_calibration_profile",
    "ufeel_set_emotion_calibration_target",
    "ufeel_set_eye_tracking_calibration_target",
    "ufeel_set_eye_tracking_head_weight",
    "ufeel_set_frame",
    "ufeel_set_hand_tracking_max_hands",
    "ufeel_set_hand_tracking_pointer_area",
    "ufeel_set_microphone",
    "ufeel_set_speech_clear_delay",
    "ufeel_set_speech_endpointer",
    "ufeel_set_speech_model",
    "ufeel_set_speech_to_text_enabled",
    "ufeel_set_speech_vocabulary",
    "ufeel_update",
    "ufeel_update_body_tracking",
    "ufeel_update_body_tracking_from_frame",
    "ufeel_update_emotions",
    "ufeel_update_emotions_from_frame",
    "ufeel_update_eye_tracking",
    "ufeel_update_eye_tracking_from_frame",
    "ufeel_update_frame",
    "ufeel_update_from_current_frame",
    "ufeel_update_from_frame",
    "ufeel_update_hand_tracking",
    "ufeel_update_hand_tracking_from_frame",
    "ufeel_update_heart_rate",
    "ufeel_update_speech_to_text",
};

constexpr UFeelFrameSource kExternalFrames{
    .kind = UFEEL_FRAME_SOURCE_EXTERNAL, .cameraIndex = 0, .utf8VideoPath = nullptr, .loop = 0};

struct Feature
{
    const char* name;
    std::int32_t flag;
    bool enabled;
};

constexpr std::array<Feature, 7> kFeatures{
    {
        {.name = "emotions", .flag = 1 << 0, .enabled = UFEEL_ENABLE_EMOTIONS != 0},
        {.name = "eye tracking", .flag = 1 << 1, .enabled = UFEEL_ENABLE_EYE_TRACKING != 0},
        {.name = "speech to text", .flag = 1 << 2, .enabled = UFEEL_ENABLE_SPEECH_TO_TEXT != 0},
        {.name = "heart rate", .flag = 1 << 3, .enabled = UFEEL_ENABLE_HEART_RATE != 0},
        {.name = "hand tracking", .flag = 1 << 4, .enabled = UFEEL_ENABLE_HAND_TRACKING != 0},
        {.name = "body tracking", .flag = 1 << 5, .enabled = UFEEL_ENABLE_BODY_TRACKING != 0},
        {.name = "face recognition", .flag = 1 << 6, .enabled = UFEEL_ENABLE_FACE_RECOGNITION != 0},
    },
};

#ifdef _WIN32
struct LibraryCloser
{
    void operator()(
        HMODULE handle
    ) const
    {
        FreeLibrary(handle);
    }
};

using Library = std::unique_ptr<std::remove_pointer_t<HMODULE>, LibraryCloser>;

auto openLibrary() -> Library
{
    const auto path = std::filesystem::path(UFEEL_TEST_WRAPPER_PATH).make_preferred();
    Library library(LoadLibraryW(path.c_str()));
    HMODULE pinned = nullptr;
    if (library != nullptr &&
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN, path.c_str(), &pinned) == 0)
    {
        return nullptr;
    }
    return library;
}

auto loadError() -> std::string
{
    return "Windows error " + std::to_string(GetLastError());
}

auto symbol(
    const Library& library, const char* name
) -> void*
{
    return reinterpret_cast<void*>(GetProcAddress(library.get(), name));
}
#else
struct LibraryCloser
{
    void operator()(
        void* handle
    ) const
    {
        dlclose(handle);
    }
};

using Library = std::unique_ptr<void, LibraryCloser>;

auto openLibrary() -> Library
{
    // OpenCV worker threads outlive ufeel_destroy: unloading would unmap the code they run.
    return Library(dlopen(UFEEL_TEST_WRAPPER_PATH, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE));
}

auto loadError() -> std::string
{
    // NOLINTNEXTLINE(concurrency-mt-unsafe): tests load the library on one thread.
    const char* error = dlerror();
    return error == nullptr ? std::string() : std::string(error);
}

auto symbol(
    const Library& library, const char* name
) -> void*
{
    return dlsym(library.get(), name);
}
#endif

template <typename Function>
auto resolve(
    const Library& library, const char* name
) -> Function
{
    return reinterpret_cast<Function>(symbol(library, name));
}

} // namespace

TEST(
    FeatureLoadingTest, ExportsEveryPublicFunction
)
{
    const auto library = openLibrary();
    ASSERT_NE(library, nullptr) << loadError();

    for (const auto* name : kExportedFunctions)
    {
        EXPECT_NE(symbol(library, name), nullptr) << name;
    }
}

TEST(
    FeatureLoadingTest, ReportsOnlyDisabledFeaturesAsUnsupported
)
{
    const auto library = openLibrary();
    ASSERT_NE(library, nullptr) << loadError();
    const auto create = resolve<decltype(&ufeel_create)>(library, "ufeel_create");
    const auto destroy = resolve<decltype(&ufeel_destroy)>(library, "ufeel_destroy");
    const auto updateFromFrame =
        resolve<decltype(&ufeel_update_from_frame)>(library, "ufeel_update_from_frame");
    ASSERT_NE(create, nullptr);
    ASSERT_NE(destroy, nullptr);
    ASSERT_NE(updateFromFrame, nullptr);

    const std::unique_ptr<UFeelProcessor, decltype(destroy)> processor(
        create(UFEEL_TEST_MODEL_DIR, UFEEL_TEST_SPEECH_MODEL_DIR, &kExternalFrames), destroy
    );
    ASSERT_NE(processor, nullptr);

    constexpr int size = 64;
    constexpr int channels = 3;
    std::array<std::uint8_t, static_cast<std::size_t>(size * size * channels)> pixels{};
    const UFeelFrame frame{
        .data = pixels.data(),
        .width = size,
        .height = size,
        .channels = channels,
        .stride = size * channels,
        .dataSize = pixels.size(),
    };

    const auto supportedFeatures =
        resolve<decltype(&ufeel_get_supported_features)>(library, "ufeel_get_supported_features");
    ASSERT_NE(supportedFeatures, nullptr);
    int32_t supported = -1;
    ASSERT_EQ(supportedFeatures(processor.get(), &supported), UFEEL_STATUS_OK);

    for (const auto& feature : kFeatures)
    {
        EXPECT_EQ(
            updateFromFrame(processor.get(), feature.flag, &frame),
            feature.enabled ? UFEEL_STATUS_OK : UFEEL_STATUS_UNSUPPORTED_FEATURE
        ) << feature.name;
        EXPECT_EQ((supported & feature.flag) != 0, feature.enabled) << feature.name;
    }

    const auto createMicrophones = resolve<decltype(&ufeel_create_microphones_result)>(
        library, "ufeel_create_microphones_result"
    );
    const auto freeMicrophones =
        resolve<decltype(&ufeel_free_microphones_result)>(library, "ufeel_free_microphones_result");
    const auto getMicrophones =
        resolve<decltype(&ufeel_get_microphones_result)>(library, "ufeel_get_microphones_result");
    const auto setMicrophone =
        resolve<decltype(&ufeel_set_microphone)>(library, "ufeel_set_microphone");
    const auto getMicrophonesChanged =
        resolve<decltype(&ufeel_get_microphones_changed)>(library, "ufeel_get_microphones_changed");
    ASSERT_NE(createMicrophones, nullptr);
    ASSERT_NE(getMicrophonesChanged, nullptr);
    ASSERT_NE(freeMicrophones, nullptr);
    ASSERT_NE(getMicrophones, nullptr);
    ASSERT_NE(setMicrophone, nullptr);

    const auto expected =
        UFEEL_ENABLE_SPEECH_TO_TEXT != 0 ? UFEEL_STATUS_OK : UFEEL_STATUS_UNSUPPORTED_FEATURE;
    const std::unique_ptr<UFeelMicrophonesResult, decltype(freeMicrophones)> microphones(
        createMicrophones(), freeMicrophones
    );
    ASSERT_NE(microphones, nullptr);
    EXPECT_EQ(getMicrophones(processor.get(), microphones.get()), expected);
    EXPECT_EQ(setMicrophone(processor.get(), nullptr), expected);
    int32_t changed = 0;
    EXPECT_EQ(getMicrophonesChanged(processor.get(), &changed), expected);
}

TEST(
    FeatureLoadingTest, ReportsBothCalibrationsAsUnsupportedOnlyWhenTheirFeatureIsDisabled
)
{
    const auto library = openLibrary();
    ASSERT_NE(library, nullptr) << loadError();
    const auto create = resolve<decltype(&ufeel_create)>(library, "ufeel_create");
    const auto destroy = resolve<decltype(&ufeel_destroy)>(library, "ufeel_destroy");
    const auto cancelEmotions = resolve<decltype(&ufeel_cancel_emotion_calibration)>(
        library, "ufeel_cancel_emotion_calibration"
    );
    const auto cancelEyeTracking = resolve<decltype(&ufeel_cancel_eye_tracking_calibration)>(
        library, "ufeel_cancel_eye_tracking_calibration"
    );
    ASSERT_NE(create, nullptr);
    ASSERT_NE(destroy, nullptr);
    ASSERT_NE(cancelEmotions, nullptr);
    ASSERT_NE(cancelEyeTracking, nullptr);

    const std::unique_ptr<UFeelProcessor, decltype(destroy)> processor(
        create(UFEEL_TEST_MODEL_DIR, UFEEL_TEST_SPEECH_MODEL_DIR, &kExternalFrames), destroy
    );
    ASSERT_NE(processor, nullptr);

    EXPECT_EQ(
        cancelEmotions(processor.get()),
        UFEEL_ENABLE_EMOTIONS != 0 ? UFEEL_STATUS_OK : UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
    EXPECT_EQ(
        cancelEyeTracking(processor.get()),
        UFEEL_ENABLE_EYE_TRACKING != 0 ? UFEEL_STATUS_OK : UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
}

TEST(
    FeatureLoadingTest, RejectsVideoFileSourcesWithoutAnImageFeature
)
{
    if (UFEEL_ENABLE_EMOTIONS != 0 || UFEEL_ENABLE_EYE_TRACKING != 0 ||
        UFEEL_ENABLE_HAND_TRACKING != 0 || UFEEL_ENABLE_BODY_TRACKING != 0 ||
        UFEEL_ENABLE_FACE_RECOGNITION != 0)
    {
        GTEST_SKIP();
    }
    const auto library = openLibrary();
    ASSERT_NE(library, nullptr) << loadError();
    const auto create = resolve<decltype(&ufeel_create)>(library, "ufeel_create");
    const auto destroy = resolve<decltype(&ufeel_destroy)>(library, "ufeel_destroy");
    const auto createError =
        resolve<decltype(&ufeel_get_create_error)>(library, "ufeel_get_create_error");
    ASSERT_NE(create, nullptr);
    ASSERT_NE(destroy, nullptr);
    ASSERT_NE(createError, nullptr);

    const UFeelFrameSource videoFile{
        .kind = UFEEL_FRAME_SOURCE_VIDEO_FILE,
        .cameraIndex = 0,
        .utf8VideoPath = "video.avi",
        .loop = 0,
    };
    const std::unique_ptr<UFeelProcessor, decltype(destroy)> processor(
        create(UFEEL_TEST_MODEL_DIR, nullptr, &videoFile), destroy
    );

    EXPECT_EQ(processor, nullptr);
    EXPECT_STREQ(
        createError(),
        "Video file sources need emotions, eye, hand or body tracking, which this build does not "
        "include"
    );
}
