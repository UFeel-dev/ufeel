#include "BodyTracking/BodyTrackingDetector.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "DataProcessor.hpp"
#include "Emotions/EmotionCalibrationModel.hpp"
#include "Emotions/EmotionDetector.hpp"
#include "Emotions/EmotionResult.hpp"
#include "Emotions/Inference/FaceDetector.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Library/HeartRate/TestSupport/HeartRateSourceFake.hpp"
#include "Library/SpeechToText/TestSupport/WavAudioSource.hpp"
#include "Library/TestSupport/Fixtures.hpp"
#include "SpeechToText/AudioCapture.hpp"
#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "SpeechToText/TestDoubles.hpp"
#include "Utils/CameraList.hpp"
#include "Utils/CameraReader.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif // RESOURCES_DIR_PATH
#ifndef DATA_PROCESSOR_MODEL_DIR_PATH
#define DATA_PROCESSOR_MODEL_DIR_PATH ""
#endif // DATA_PROCESSOR_MODEL_DIR_PATH

namespace
{

constexpr HeartRateResult kHeartRate{.bpm = 72, .status = HeartRateStatus::Valid};

auto makeAudioSource() -> std::unique_ptr<WavAudioSource>
{
    return std::make_unique<WavAudioSource>(std::vector<int16_t>(AudioCapture::framesPerBuffer));
}

auto makeDevices(
    std::function<bool(cv::Mat&)> frameReader = frameSequence({}),
    std::unique_ptr<AudioSource> audioSource = makeAudioSource()
) -> DataProcessorDevices
{
    DataProcessorDevices devices{
        .frameReader = std::move(frameReader),
        .audioSource = std::move(audioSource),
    };
    devices.heartRateSources.push_back(std::make_unique<HeartRateSourceFake>(kHeartRate));
    return devices;
}

auto createProcessor(
    DataProcessorDevices devices = makeDevices()
) -> DataProcessor
{
    return {DATA_PROCESSOR_MODEL_DIR_PATH, "fake-model", std::move(devices)};
}

class PairedHeartRateSource final : public HeartRateSource
{
public:

    explicit PairedHeartRateSource(
        std::string& code
    )
        : code_(code)
    {
    }

    [[nodiscard]] auto read() const -> HeartRateResult override
    {
        return kHeartRate;
    }

    void setPairingCode(
        std::string_view code
    ) override
    {
        code_ = code;
    }

private:

    std::string& code_;
};

class CountingCamera final : public CameraDevice
{
public:

    explicit CountingCamera(
        int& decodes
    )
        : decodes_(&decodes)
    {
    }

    auto open(
        const CameraSettings& /*settings*/
    ) -> bool override
    {
        return true;
    }

    auto grab() -> bool override
    {
        return true;
    }

    auto retrieve(
        cv::Mat& frame
    ) -> bool override
    {
        ++*decodes_;
        frame = cv::Mat(8, 8, CV_8UC3, cv::Scalar::all(*decodes_));
        return true;
    }

    void release() override {}

private:

    int* decodes_;
};

auto startSpeech() -> std::unique_ptr<DataProcessor>
{
    auto audioSource = makeAudioSource();
    auto* audio = audioSource.get();
    auto processor = std::make_unique<DataProcessor>(
        DATA_PROCESSOR_MODEL_DIR_PATH,
        "fake-model",
        makeDevices(frameSequence({}), std::move(audioSource))
    );
    processor->toggleSpeechToText(true);
    EXPECT_TRUE(audio->waitUntilDrained());
    return processor;
}

} // namespace

TEST(
    DataProcessorTest, SupportsEveryFeatureWhenAllAreBuilt
)
{
    EXPECT_TRUE(
        DataProcessor::isBuiltIn(
            Emotions | EyeTracking | Speech | HeartRate | HandTracking | BodyTracking |
            FaceRecognition
        )
    );
}

TEST(
    DataProcessorTest, RejectsInvalidDetectionFlags
)
{
    auto processor = createProcessor();

    EXPECT_EQ(
        processor.updateFromFrame(1U << 8U, cv::Mat{}), DataProcessorStatus::InvalidDetectionType
    );
    EXPECT_EQ(processor.update(1U << 8U), DataProcessorStatus::InvalidDetectionType);
#if !UFEEL_ENABLE_EMOTIONS
    EXPECT_EQ(processor.update(Emotions), DataProcessorStatus::UnsupportedFeature);
#endif
#if !UFEEL_ENABLE_EYE_TRACKING
    EXPECT_EQ(processor.update(EyeTracking), DataProcessorStatus::UnsupportedFeature);
#endif
#if !UFEEL_ENABLE_SPEECH_TO_TEXT
    EXPECT_EQ(processor.update(Speech), DataProcessorStatus::UnsupportedFeature);
#endif
#if !UFEEL_ENABLE_HEART_RATE
    EXPECT_EQ(processor.update(HeartRate), DataProcessorStatus::UnsupportedFeature);
#endif
#if !UFEEL_ENABLE_HAND_TRACKING
    EXPECT_EQ(processor.update(HandTracking), DataProcessorStatus::UnsupportedFeature);
#endif
#if !UFEEL_ENABLE_BODY_TRACKING
    EXPECT_EQ(processor.update(BodyTracking), DataProcessorStatus::UnsupportedFeature);
#endif
#if !UFEEL_ENABLE_FACE_RECOGNITION
    EXPECT_EQ(processor.update(FaceRecognition), DataProcessorStatus::UnsupportedFeature);
#endif
}

TEST(
    DataProcessorTest, RequiresInjectedFrameReader
)
{
    EXPECT_THROW(
        DataProcessor(DATA_PROCESSOR_MODEL_DIR_PATH, "fake-model", std::function<bool(cv::Mat&)>{}),
        std::invalid_argument
    );
}

TEST(
    DataProcessorTest, ReportsAnUnavailableCamera
)
{
    auto devices = makeDevices();
    devices.frameReader = nullptr;
    devices.frameSource.cameraIndex = 999999;
    auto processor = createProcessor(std::move(devices));
    const cv::Mat frame(8, 8, CV_8UC3, cv::Scalar(0, 0, 0));
    ASSERT_EQ(processor.setFrame(frame), DataProcessorStatus::Ok);

    EXPECT_EQ(processor.updateFrame(), DataProcessorStatus::CameraUnavailable);
    EXPECT_TRUE(processor.getFrame().empty());
    EXPECT_EQ(processor.update(Emotions | EyeTracking), DataProcessorStatus::CameraUnavailable);
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FrameUnavailable);
    EXPECT_EQ(processor.updateEmotions(), DataProcessorStatus::CameraUnavailable);
    EXPECT_EQ(processor.updateEyeTracking(), DataProcessorStatus::CameraUnavailable);
    EXPECT_EQ(processor.updateHandTracking(), DataProcessorStatus::CameraUnavailable);
    EXPECT_EQ(processor.getHandTracking().status, HandTrackingStatus::FrameUnavailable);
    EXPECT_EQ(processor.updateBodyTracking(), DataProcessorStatus::CameraUnavailable);
    EXPECT_EQ(processor.getBodyTracking().status, BodyTrackingStatus::FrameUnavailable);
}

TEST(
    DataProcessorTest, DecodesACameraFrameOnlyWhenItIsUsed
)
{
    int decodes = 0;
    auto devices = makeDevices();
    devices.frameReader = nullptr;
    devices.camera = std::make_unique<CountingCamera>(decodes);
    auto processor = createProcessor(std::move(devices));

    ASSERT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
    ASSERT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
    EXPECT_EQ(decodes, 0);

    EXPECT_FALSE(processor.getFrame().empty());
    EXPECT_FALSE(processor.getFrame().empty());
    EXPECT_EQ(decodes, 1);

    const cv::Mat frame(8, 8, CV_8UC3, cv::Scalar::all(200));
    ASSERT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
    ASSERT_EQ(processor.setFrame(frame), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getFrame().at<std::uint8_t>(0, 0), 200U);
    EXPECT_EQ(decodes, 1);
}

TEST(
    DataProcessorTest, SelectsOnlyListedCamerasOfACameraSource
)
{
    auto devices = makeDevices();
    devices.frameReader = nullptr;
    devices.frameSource.cameraIndex = 999999;
    devices.cameraLister = [] -> std::vector<CameraInfo> {
        return {{.id = "usb-cam", .name = "Webcam", .path = cameraIndexPath(999999)}};
    };
    auto processor = createProcessor(std::move(devices));

    ASSERT_EQ(processor.cameras().size(), 1U);
    EXPECT_TRUE(processor.cameras().at(0).isDefault);
    EXPECT_EQ(
        processor.selectCamera("missing", 0, 0, CameraFormat::Any),
        DataProcessorStatus::InvalidArgument
    );
    EXPECT_EQ(
        processor.selectCamera("usb-cam", -1, 0, CameraFormat::Any),
        DataProcessorStatus::InvalidArgument
    );
    EXPECT_EQ(
        processor.selectCamera("usb-cam", 1280, 720, CameraFormat::Mjpg), DataProcessorStatus::Ok
    );
    EXPECT_EQ(processor.updateFrame(), DataProcessorStatus::CameraUnavailable);

    auto withFrameReader = createProcessor();
    EXPECT_EQ(
        withFrameReader.selectCamera("", 0, 0, CameraFormat::Any), DataProcessorStatus::InvalidState
    );
}

TEST(
    DataProcessorTest, OwnsFramesAndRejectsEmptyReplacement
)
{
    auto processor = createProcessor();
    cv::Mat input(2, 2, CV_8UC1, cv::Scalar(17));

    ASSERT_EQ(processor.setFrame(input), DataProcessorStatus::Ok);
    input.setTo(cv::Scalar(99));

    const auto stored = processor.getFrame();
    ASSERT_FALSE(stored.empty());
    EXPECT_EQ(stored.at<std::uint8_t>(0, 0), 17U);
    EXPECT_EQ(processor.setFrame(cv::Mat{}), DataProcessorStatus::InvalidFrame);
    EXPECT_EQ(processor.getFrame().at<std::uint8_t>(0, 0), 17U);
}

TEST(
    DataProcessorTest, FrameFreeOperationsDoNotRequireAnImage
)
{
    auto processor = createProcessor();

    EXPECT_EQ(processor.updateFromFrame(None, cv::Mat{}), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.updateFromFrame(Speech, cv::Mat{}), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.updateSpeechToText(), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getSpeechToText().status, SpeechToTextStatus::Disabled);
    EXPECT_TRUE(processor.getSpeechToText().text.empty());
    EXPECT_EQ(processor.updateHeartRate(), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getHeartRate().bpm, kHeartRate.bpm);
}

TEST(
    DataProcessorTest, RoutesEyeTrackingAndHeartRateDetectionFlags
)
{
    auto processor = createProcessor();
    const cv::Mat frame(480, 640, CV_8UC3, cv::Scalar(0, 0, 0));

    EXPECT_EQ(processor.updateFromFrame(EyeTracking, frame), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FaceUnavailable);

    EXPECT_EQ(processor.updateFromFrame(HeartRate, cv::Mat{}), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getHeartRate().status, kHeartRate.status);
    EXPECT_EQ(processor.getHeartRate().bpm, kHeartRate.bpm);
}

TEST(
    DataProcessorTest, TracksHands
)
{
    auto processor = createProcessor();
    const cv::Mat hand = cv::imread(RESOURCES_DIR_PATH "/hand.jpg");
    const cv::Mat blank(480, 640, CV_8UC3, cv::Scalar(0, 0, 0));
    ASSERT_FALSE(hand.empty());

    EXPECT_EQ(processor.getHandTracking().status, HandTrackingStatus::HandUnavailable);
    EXPECT_EQ(processor.updateFromFrame(HandTracking, hand), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getHandTracking().status, HandTrackingStatus::Valid);
    EXPECT_EQ(processor.getHandTracking().hands.size(), 1U);

    EXPECT_EQ(processor.updateHandTrackingFromFrame(blank), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getHandTracking().status, HandTrackingStatus::HandUnavailable);
    EXPECT_EQ(processor.updateHandTrackingFromFrame(cv::Mat{}), DataProcessorStatus::InvalidFrame);
    EXPECT_EQ(processor.getHandTracking().status, HandTrackingStatus::FrameUnavailable);
}

TEST(
    DataProcessorTest, TracksABody
)
{
    auto processor = createProcessor();
    const cv::Mat astronaut = cv::imread(RESOURCES_DIR_PATH "/astronaut.png");
    const cv::Mat blank(480, 640, CV_8UC3, cv::Scalar(0, 0, 0));
    ASSERT_FALSE(astronaut.empty());

    EXPECT_EQ(processor.getBodyTracking().status, BodyTrackingStatus::BodyUnavailable);
    EXPECT_EQ(processor.updateFromFrame(BodyTracking, astronaut), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getBodyTracking().status, BodyTrackingStatus::Valid);

    EXPECT_EQ(processor.updateBodyTrackingFromFrame(blank), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getBodyTracking().status, BodyTrackingStatus::BodyUnavailable);
    EXPECT_EQ(processor.updateBodyTrackingFromFrame(cv::Mat{}), DataProcessorStatus::InvalidFrame);
    EXPECT_EQ(processor.getBodyTracking().status, BodyTrackingStatus::FrameUnavailable);
}

TEST(
    DataProcessorTest, ValidatesHandTrackingSettings
)
{
    auto processor = createProcessor();

    EXPECT_EQ(processor.setHandTrackingMaxHands(1), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.setHandTrackingMaxHands(3), DataProcessorStatus::InvalidArgument);
    EXPECT_EQ(
        processor.setHandTrackingPointerArea({.x = 0.0F, .y = 0.0F, .width = 1.0F, .height = 1.0F}),
        DataProcessorStatus::Ok
    );
    EXPECT_EQ(
        processor.setHandTrackingPointerArea({.x = 0.5F, .y = 0.5F, .width = 1.0F, .height = 1.0F}),
        DataProcessorStatus::InvalidArgument
    );
}

TEST(
    DataProcessorTest, SpeechToggleUpdatesStoredResult
)
{
    speech_to_text_test::VoskFake::reset();
    auto processor = startSpeech();

    EXPECT_EQ(processor->updateSpeechToText(), DataProcessorStatus::Ok);
    EXPECT_EQ(processor->getSpeechToText().status, SpeechToTextStatus::Valid);
    EXPECT_EQ(processor->getSpeechToText().text, "hello");
    EXPECT_EQ(processor->updateFromFrame(Speech, cv::Mat{}), DataProcessorStatus::Ok);
    EXPECT_EQ(processor->getSpeechToText().status, SpeechToTextStatus::Valid);

    processor->toggleSpeechToText(false);
    EXPECT_EQ(processor->getSpeechToText().status, SpeechToTextStatus::Disabled);
    EXPECT_TRUE(processor->getSpeechToText().text.empty());
}

TEST(
    DataProcessorTest, ReportsNoSpeechWhenRecognitionHasNoText
)
{
    speech_to_text_test::VoskFake::reset();
    speech_to_text_test::VoskFake::setPartialResult(R"({"partial": ""})");
    speech_to_text_test::VoskFake::setFinalizedResult(R"({"text": ""})");
    auto processor = startSpeech();

    EXPECT_EQ(processor->updateSpeechToText(), DataProcessorStatus::Ok);
    EXPECT_EQ(processor->getSpeechToText().status, SpeechToTextStatus::NoSpeech);
    EXPECT_EQ(processor->updateFromFrame(Speech, cv::Mat{}), DataProcessorStatus::Ok);
    EXPECT_EQ(processor->getSpeechToText().status, SpeechToTextStatus::NoSpeech);
    processor->toggleSpeechToText(false);
}

TEST(
    DataProcessorTest, FrameFailureUpdatesOnlyRequestedFeatureResults
)
{
    auto processor = createProcessor();
    const cv::Mat frame(480, 640, CV_8UC3, cv::Scalar(0, 0, 0));
    ASSERT_EQ(processor.updateFromFrame(Emotions | EyeTracking, frame), DataProcessorStatus::Ok);

    EXPECT_EQ(
        processor.updateFromFrame(Emotions | EyeTracking, cv::Mat{}),
        DataProcessorStatus::InvalidFrame
    );
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FrameUnavailable);

    ASSERT_EQ(processor.updateEmotionsFromFrame(frame), DataProcessorStatus::Ok);
    ASSERT_EQ(processor.updateEyeTrackingFromFrame(frame), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.updateFromFrame(Emotions, cv::Mat{}), DataProcessorStatus::InvalidFrame);
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FaceUnavailable);
}

TEST(
    DataProcessorTest, EmptyFramesSetFeatureResultsToUnavailable
)
{
    auto processor = createProcessor();

    EXPECT_EQ(processor.updateEmotionsFromFrame(cv::Mat{}), DataProcessorStatus::InvalidFrame);
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEmotionsFromFrame(cv::Mat{}).status, EmotionStatus::FrameUnavailable);

    EXPECT_EQ(processor.updateEyeTrackingFromFrame(cv::Mat{}), DataProcessorStatus::InvalidFrame);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FrameUnavailable);
    EXPECT_EQ(
        processor.getEyeTrackingFromFrame(cv::Mat{}).status, EyeTrackingStatus::FrameUnavailable
    );
}

TEST(
    DataProcessorTest, ProcessesImageFeaturesFromProvidedFrame
)
{
    auto processor = createProcessor();
    const auto face = loadFaceFrame();
    const auto blank = makeBlankFrame();
    ASSERT_FALSE(face.empty());

    EXPECT_EQ(processor.updateFromFrame(Emotions | EyeTracking, face), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getFrame().size(), face.size());
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::Valid);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::NotCalibrated);

    EXPECT_EQ(processor.updateEmotionsFromFrame(blank), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FaceUnavailable);
    EXPECT_EQ(processor.getEmotionsFromFrame(face).status, EmotionStatus::Valid);
    EXPECT_EQ(processor.getEmotionsFromFrame(blank).status, EmotionStatus::FaceUnavailable);
    EXPECT_EQ(processor.updateEyeTrackingFromFrame(blank), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FaceUnavailable);
    EXPECT_EQ(processor.getEyeTrackingFromFrame(blank).status, EyeTrackingStatus::FaceUnavailable);
}

TEST(
    DataProcessorTest, UpdatesFeaturesFromInjectedFrameReader
)
{
    const auto face = loadFaceFrame();
    ASSERT_FALSE(face.empty());
    auto processor = createProcessor(makeDevices(frameSequence({face, makeBlankFrame()})));

    EXPECT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getFrame().size(), face.size());
    EXPECT_EQ(processor.updateEmotions(), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FaceUnavailable);
    EXPECT_EQ(processor.updateEyeTracking(), DataProcessorStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FrameUnavailable);
}

TEST(
    DataProcessorTest, ForwardsEyeTrackingCalibrationOperations
)
{
    auto processor = createProcessor();

    EXPECT_FALSE(processor.setEyeTrackingCalibrationTarget(0.5F, 0.5F));
    processor.beginEyeTrackingCalibration();
    EXPECT_FALSE(processor.setEyeTrackingCalibrationTarget(-0.1F, 0.5F));
    EXPECT_FALSE(processor.setEyeTrackingCalibrationTarget(0.5F, 1.1F));
    EXPECT_TRUE(processor.setEyeTrackingCalibrationTarget(0.5F, 0.5F));

    const auto progress = processor.getEyeTrackingCalibrationProgress();
    EXPECT_EQ(progress.targetCount, 1U);
    EXPECT_EQ(progress.targetsWithEnoughSamples, 0U);
    EXPECT_FALSE(processor.finishEyeTrackingCalibration());
    EXPECT_NE(
        processor.getEyeTrackingCalibrationDiagnostics().failureReason,
        EyeTrackingCalibrationFailureReason::None
    );

    processor.beginEyeTrackingCalibration();
    processor.cancelEyeTrackingCalibration();
    processor.clearEyeTrackingCalibration();
    EXPECT_FALSE(processor.finishEyeTrackingCalibration());
    EXPECT_FALSE(processor.saveEyeTrackingCalibrationProfile("/missing/path/profile.json"));
    EXPECT_FALSE(processor.loadEyeTrackingCalibrationProfile("/missing/path/profile.json"));
    EXPECT_FALSE(processor.correctEyeTrackingDrift(0.5F, 0.5F));
    processor.resetEyeTrackingDriftCorrection();
}

TEST(
    DataProcessorTest, ForwardsEmotionCalibrationOperations
)
{
    auto processor = createProcessor();

    EXPECT_FALSE(processor.setEmotionCalibrationTarget("happy"));
    EXPECT_TRUE(processor.beginEmotionCalibration());
    EXPECT_FALSE(processor.setEmotionCalibrationTarget("joy"));
    EXPECT_TRUE(processor.setEmotionCalibrationTarget("happy"));

    const auto progress = processor.getEmotionCalibrationProgress();
    EXPECT_EQ(progress.targetCount, 7U);
    EXPECT_EQ(progress.samplesForCurrentTarget, 0U);
    EXPECT_FALSE(processor.finishEmotionCalibration());
    EXPECT_EQ(
        processor.getEmotionCalibrationDiagnostics().failureReason,
        EmotionCalibrationFailureReason::MissingEmotions
    );

    EXPECT_TRUE(processor.beginEmotionCalibration());
    processor.cancelEmotionCalibration();
    processor.clearEmotionCalibration();
    EXPECT_FALSE(processor.finishEmotionCalibration());
    EXPECT_FALSE(processor.saveEmotionCalibrationProfile("/missing/path/profile.txt"));
    EXPECT_FALSE(processor.loadEmotionCalibrationProfile("/missing/path/profile.txt"));
}

TEST(
    DataProcessorTest, ForwardsMicrophoneOperationsToTheAudioSource
)
{
    auto processor = createProcessor();

    EXPECT_EQ(processor.updateMicrophones(), DataProcessorStatus::Ok);
    EXPECT_TRUE(processor.getMicrophones().empty());
    EXPECT_EQ(processor.selectMicrophone(""), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.selectMicrophone("USB"), DataProcessorStatus::InvalidArgument);
    EXPECT_EQ(processor.updateMicrophonesChanged(), DataProcessorStatus::Ok);
    EXPECT_FALSE(processor.getMicrophonesChanged());
}

TEST(
    DataProcessorTest, ValidatesTheSpeechEndpointer
)
{
    auto processor = createProcessor();

    EXPECT_EQ(processor.setSpeechEndpointer({}), DataProcessorStatus::Ok);
    for (const SpeechEndpointer& invalid : {
             SpeechEndpointer{.mode = -1},
             SpeechEndpointer{.mode = 4},
             SpeechEndpointer{.startMaxSeconds = 0.0F},
             SpeechEndpointer{.endSilenceSeconds = -1.0F},
             SpeechEndpointer{.maxSeconds = std::numeric_limits<float>::quiet_NaN()},
         })
    {
        EXPECT_EQ(processor.setSpeechEndpointer(invalid), DataProcessorStatus::InvalidArgument);
    }
}

TEST(
    DataProcessorTest, PollsUtterancesAndLooksUpWords
)
{
    speech_to_text_test::VoskFake::reset();
    auto processor = createProcessor();
    std::optional<SpeechUtterance> utterance = SpeechUtterance{};
    bool known = false;

    EXPECT_EQ(processor.pollSpeechUtterance(utterance), DataProcessorStatus::Ok);
    EXPECT_FALSE(utterance.has_value());
    EXPECT_EQ(processor.isSpeechWordKnown("hello", known), DataProcessorStatus::Ok);
    EXPECT_TRUE(known);
    EXPECT_EQ(processor.isSpeechWordKnown("", known), DataProcessorStatus::Ok);
    EXPECT_FALSE(known);
}

TEST(
    DataProcessorTest, SpeechOperationsNeedASpeechModel
)
{
    DataProcessor processor(DATA_PROCESSOR_MODEL_DIR_PATH, "", makeDevices());
    std::optional<SpeechUtterance> utterance = SpeechUtterance{};
    bool known = true;

    EXPECT_FALSE(processor.isSupported(Speech));
    EXPECT_EQ(processor.setSpeechEndpointer({}), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.pollSpeechUtterance(utterance), DataProcessorStatus::UnsupportedFeature);
    EXPECT_FALSE(utterance.has_value());
    EXPECT_EQ(processor.isSpeechWordKnown("hello", known), DataProcessorStatus::UnsupportedFeature);
    EXPECT_FALSE(known);
    EXPECT_EQ(processor.setSpeechVocabulary({"hello"}), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.setSpeechModel("model"), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(
        processor.setSpeechClearDelay(std::chrono::milliseconds(1)),
        DataProcessorStatus::UnsupportedFeature
    );
    EXPECT_EQ(processor.updateSpeechToText(), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.updateMicrophones(), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.selectMicrophone(""), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.updateMicrophonesChanged(), DataProcessorStatus::UnsupportedFeature);
}

TEST(
    DataProcessorTest, ValidatesTheHeartRatePairingCode
)
{
    auto processor = createProcessor();

    EXPECT_EQ(processor.setHeartRatePairingCode("1234"), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.setHeartRatePairingCode(""), DataProcessorStatus::Ok);
    EXPECT_EQ(
        processor.setHeartRatePairingCode("12345678901234567"), DataProcessorStatus::InvalidArgument
    );
    EXPECT_EQ(processor.setHeartRatePairingCode("12:34"), DataProcessorStatus::InvalidArgument);
}

TEST(
    DataProcessorTest, ReportsTheVariabilityOfTheHeartRateSource
)
{
    auto devices = makeDevices();
    devices.heartRateSources.clear();
    devices.heartRateSources.push_back(std::make_unique<HeartRateSourceFake>(kHeartRate, 31.5));
    auto processor = createProcessor(std::move(devices));
    EXPECT_FALSE(processor.getHeartRateVariability().has_value());

    EXPECT_EQ(processor.updateHeartRate(), DataProcessorStatus::Ok);

    EXPECT_EQ(processor.getHeartRateVariability(), 31.5);
}

TEST(
    DataProcessorTest, AppliesThePairingCodeGivenBeforeTheFirstReading
)
{
    std::string received;
    auto devices = makeDevices();
    devices.heartRateSources.clear();
    devices.heartRateSources.push_back(std::make_unique<PairedHeartRateSource>(received));
    auto processor = createProcessor(std::move(devices));

    EXPECT_EQ(processor.setHeartRatePairingCode("4821"), DataProcessorStatus::Ok);
    EXPECT_TRUE(received.empty());

    EXPECT_EQ(processor.updateHeartRate(), DataProcessorStatus::Ok);
    EXPECT_EQ(received, "4821");

    EXPECT_EQ(processor.setHeartRatePairingCode("1234"), DataProcessorStatus::Ok);
    EXPECT_EQ(received, "1234");
}

TEST(
    DataProcessorTest, KeepsTrackingAfterAHeadWeightChange
)
{
    auto processor = createProcessor();
    const cv::Mat frame(480, 640, CV_8UC3, cv::Scalar(0, 0, 0));

    processor.setEyeTrackingHeadWeight(0.25F);
    processor.setEyeTrackingHeadWeight(std::numeric_limits<float>::infinity());

    EXPECT_EQ(processor.updateFromFrame(EyeTracking, frame), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FaceUnavailable);
}

TEST(
    DataProcessorTest, RemembersAndForgetsAFace
)
{
    auto processor = createProcessor();
    const cv::Mat astronaut = cv::imread(RESOURCES_DIR_PATH "/astronaut.png");
    ASSERT_FALSE(astronaut.empty());

    EXPECT_EQ(processor.updateFaceRecognitionFromFrame(astronaut), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getFaceRecognition().status, FaceRecognitionStatus::Unknown);
    processor.beginRememberingFace();
    EXPECT_EQ(processor.getFaceRecognition().status, FaceRecognitionStatus::Remembering);
    processor.cancelRememberingFace();
    EXPECT_EQ(processor.getFaceRecognition().status, FaceRecognitionStatus::FaceUnavailable);

    EXPECT_EQ(
        processor.updateFaceRecognitionFromFrame(cv::Mat{}), DataProcessorStatus::InvalidFrame
    );
    EXPECT_EQ(processor.getFaceRecognition().status, FaceRecognitionStatus::FrameUnavailable);
    EXPECT_EQ(processor.updateFaceRecognition(), DataProcessorStatus::FrameUnavailable);

    EXPECT_TRUE(processor.getPeople().empty());
    EXPECT_FALSE(processor.forgetPerson(1));
    EXPECT_FALSE(processor.loadPeople("missing-people.txt"));
    EXPECT_NO_THROW(processor.forgetEveryone());
}

TEST(
    DataProcessorTest, LoadingPeopleForgetsWhoWasRecognized
)
{
    auto processor = createProcessor();
    const cv::Mat astronaut = cv::imread(RESOURCES_DIR_PATH "/astronaut.png");
    ASSERT_FALSE(astronaut.empty());
    const auto path = std::filesystem::temp_directory_path() / "ufeel-data-processor-people.txt";
    ASSERT_TRUE(processor.savePeople(path.string()));
    ASSERT_EQ(processor.updateFaceRecognitionFromFrame(astronaut), DataProcessorStatus::Ok);
    ASSERT_EQ(processor.getFaceRecognition().status, FaceRecognitionStatus::Unknown);

    EXPECT_TRUE(processor.loadPeople(path.string()));
    std::filesystem::remove(path);

    EXPECT_EQ(processor.getFaceRecognition().status, FaceRecognitionStatus::FaceUnavailable);
}

TEST(
    DataProcessorTest, UpdatesEveryImageFeatureFromAGreyFrame
)
{
    auto processor = createProcessor();
    const cv::Mat grey = cv::imread(RESOURCES_DIR_PATH "/astronaut.png", cv::IMREAD_GRAYSCALE);
    ASSERT_FALSE(grey.empty());

    EXPECT_EQ(
        processor.updateFromFrame(
            Emotions | EyeTracking | FaceRecognition | HandTracking | BodyTracking, grey
        ),
        DataProcessorStatus::Ok
    );

    EXPECT_EQ(processor.getHandTracking().status, HandTrackingStatus::HandUnavailable);
    EXPECT_EQ(processor.getBodyTracking().status, BodyTrackingStatus::Valid);
}

TEST(
    DataProcessorTest, FollowingTheOnlyFaceChangesNoResult
)
{
    const std::string models(DATA_PROCESSOR_MODEL_DIR_PATH);
    const cv::Mat astronaut = cv::imread(RESOURCES_DIR_PATH "/astronaut.png");
    ASSERT_FALSE(astronaut.empty());
    FaceDetector faces(models + "/Emotions/face_detection_yunet_2023mar.onnx");
    const cv::Rect2f face = faces.detect(astronaut).value_or(FaceDetection{}).box;
    ASSERT_FALSE(face.empty());
    const auto width = static_cast<float>(astronaut.cols);
    const auto height = static_cast<float>(astronaut.rows);
    const cv::Rect2f followed(
        face.x / width, face.y / height, face.width / width, face.height / height
    );

    EmotionDetector emotions{std::filesystem::path(models)};
    EmotionDetector followedEmotions{std::filesystem::path(models)};
    EyeTrackingDetector eyes(models);
    EyeTrackingDetector followedEyes(models);
    BodyTrackingDetector body(models);
    BodyTrackingDetector followedBody(models);
    auto now = std::chrono::steady_clock::now();
    for (int brightness = 0; brightness < 12; ++brightness)
    {
        cv::Mat frame;
        astronaut.convertTo(frame, -1, 1.0, brightness);
        now += std::chrono::milliseconds(200);
        followedEmotions.follow(followed);
        followedEyes.follow(followed);
        followedBody.follow(followed);

        EXPECT_EQ(emotions.process(frame, now).scores, followedEmotions.process(frame, now).scores);
        const auto gaze = eyes.process(frame, now);
        const auto followedGaze = followedEyes.process(frame, now);
        EXPECT_EQ(gaze.status, followedGaze.status);
        EXPECT_EQ(gaze.gazeX, followedGaze.gazeX);
        EXPECT_EQ(gaze.gazeY, followedGaze.gazeY);
        const auto nose = body.process(frame, now).body.landmarks.at(0);
        const auto followedNose = followedBody.process(frame, now).body.landmarks.at(0);
        EXPECT_EQ(nose.x, followedNose.x);
        EXPECT_EQ(nose.y, followedNose.y);
    }
}
