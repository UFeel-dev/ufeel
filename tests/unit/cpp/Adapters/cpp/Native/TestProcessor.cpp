#include "Adapters/cpp/TestSupport/FakeProcessor.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "DataProcessor.hpp"
#include "Emotions/EmotionResult.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Model/Camera.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/Frame.hpp"
#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"
#include "ufeel/Model/Status.hpp"
#include "ufeel/Native/Error.hpp"
#include "ufeel/Native/Processor.hpp"

#include <chrono>
#include <cstdint>
#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

template <typename Function>
auto errorStatus(
    Function&& function
) -> std::optional<ufeel::Status>
{
    try
    {
        std::forward<Function>(function)();
    }
    catch (const ufeel::Error& error)
    {
        return error.status();
    }
    return std::nullopt;
}

} // namespace

TEST(
    ProcessorTest, RejectsInvalidConstructionArguments
)
{
    EXPECT_THROW(static_cast<void>(ufeel::Processor::adopt(nullptr)), std::invalid_argument);
    EXPECT_THROW(ufeel::Processor("", "speech"), std::invalid_argument);
}

TEST(
    ProcessorTest, ThrowsWhenUsedAfterBeingMoved
)
{
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::Processor owner = std::move(processor);

    // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_THROW(static_cast<void>(processor.heartRate()), std::logic_error);
}

TEST(
    ProcessorTest, ForwardsTheHeartRatePairingCode
)
{
    auto [backend, processor] = makeFakeProcessor();

    processor.setHeartRatePairingCode("4821");
    EXPECT_EQ(backend->pairingCode, "4821");

    backend->heartRateStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_EQ(
        errorStatus([&processor] -> void { processor.setHeartRatePairingCode("4:8"); }),
        ufeel::Status::InvalidArgument
    );
}

TEST(
    ProcessorTest, ReadsTrackedHands
)
{
    auto [backend, processor] = makeFakeProcessor();
    Hand hand;
    hand.id = 3;
    hand.handedness = Handedness::Left;
    hand.landmarks.at(8) = {.x = 0.4F, .y = 0.3F, .z = -0.1F};
    hand.gesture = HandGesture::Victory;
    hand.extendedFingers = HandFingerIndex | HandFingerMiddle;
    hand.fingerCurl = {0.9F, 0.1F, 0.1F, 0.8F, 0.8F};
    hand.pinching = true;
    hand.pinchCount = 2;
    hand.lastSwipe = HandSwipe::Up;
    hand.feedback = HandFeedbackTooFar;
    backend->handTracking = {.status = HandTrackingStatus::Valid, .hands = {hand}};

    const auto result = processor.handTracking();

    ASSERT_TRUE(result.isValid());
    ASSERT_EQ(result.hands.size(), 1U);
    const auto& read = result.hands.front();
    EXPECT_EQ(read.id, 3);
    EXPECT_EQ(read.handedness, ufeel::Handedness::Left);
    EXPECT_FLOAT_EQ(read.landmarks.at(8).z, -0.1F);
    EXPECT_EQ(read.gesture, ufeel::HandGesture::Victory);
    EXPECT_EQ(read.extendedFingers, ufeel::HandFingers::Index | ufeel::HandFingers::Middle);
    EXPECT_FLOAT_EQ(read.fingerCurl.at(3), 0.8F);
    EXPECT_TRUE(read.pinching);
    EXPECT_EQ(read.pinchCount, 2U);
    EXPECT_EQ(read.lastSwipe, ufeel::HandSwipe::Up);
    EXPECT_EQ(read.feedback, ufeel::HandFeedback::TooFar);
    EXPECT_TRUE(result.find(ufeel::Handedness::Left).has_value());
    EXPECT_FALSE(result.find(ufeel::Handedness::Right).has_value());

    backend->handTracking = {.status = HandTrackingStatus::HandUnavailable, .hands = {}};
    EXPECT_EQ(processor.handTracking().status, ufeel::HandTrackingStatus::HandUnavailable);
    backend->unsupportedFeatures = HandTracking;
    EXPECT_EQ(processor.handTracking().status, ufeel::HandTrackingStatus::UnsupportedFeature);
}

TEST(
    ProcessorTest, ReadsTheTrackedBody
)
{
    auto [backend, processor] = makeFakeProcessor();
    Body body;
    body.presence = 0.9F;
    body.box.width = 0.3F;
    body.landmarks.at(15) = {.x = 0.4F, .y = 0.3F, .z = -0.1F, .visibility = 0.8F};
    body.positionX = 0.7F;
    body.lean = 4.0F;
    body.leftArm = {.angle = 90.0F, .bend = 5.0F, .visibility = 0.9F};
    body.rightArm.angle = 180.0F;
    body.feedback = BodyFeedbackLeftEdge;
    backend->bodyTracking = {.status = BodyTrackingStatus::Valid, .body = body};

    const auto result = processor.bodyTracking();

    ASSERT_TRUE(result.isValid());
    EXPECT_FLOAT_EQ(result.body.presence, 0.9F);
    EXPECT_FLOAT_EQ(result.body.box.width, 0.3F);
    EXPECT_FLOAT_EQ(result.body.landmarks.at(15).visibility, 0.8F);
    EXPECT_FLOAT_EQ(result.body.positionX, 0.7F);
    EXPECT_FLOAT_EQ(result.body.lean, 4.0F);
    EXPECT_FLOAT_EQ(result.body.leftArm.angle, 90.0F);
    EXPECT_FLOAT_EQ(result.body.leftArm.bend, 5.0F);
    EXPECT_FLOAT_EQ(result.body.rightArm.angle, 180.0F);
    EXPECT_EQ(result.body.feedback, ufeel::BodyFeedback::LeftEdge);

    backend->bodyTracking = {.status = BodyTrackingStatus::BodyUnavailable, .body = {}};
    EXPECT_EQ(processor.bodyTracking().status, ufeel::BodyTrackingStatus::BodyUnavailable);
    backend->unsupportedFeatures = BodyTracking;
    EXPECT_EQ(processor.bodyTracking().status, ufeel::BodyTrackingStatus::UnsupportedFeature);
}

TEST(
    ProcessorTest, ReadsTheRecognizedPerson
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->faceRecognition = {
        .status = FaceRecognitionStatus::Valid,
        .personId = 3,
        .similarity = 0.8F,
        .rememberProgress = 1.0F,
        .face = {.x = 0.1F, .y = 0.2F, .width = 0.3F, .height = 0.4F},
    };

    const auto result = processor.faceRecognition();

    ASSERT_TRUE(result.isValid());
    EXPECT_EQ(result.personId, 3U);
    EXPECT_FLOAT_EQ(result.similarity, 0.8F);
    EXPECT_FLOAT_EQ(result.rememberProgress, 1.0F);
    EXPECT_FLOAT_EQ(result.face.height, 0.4F);

    backend->faceRecognition = {.status = FaceRecognitionStatus::Unknown};
    EXPECT_EQ(processor.faceRecognition().status, ufeel::FaceRecognitionStatus::Unknown);
    backend->unsupportedFeatures = FaceRecognition;
    EXPECT_EQ(processor.faceRecognition().status, ufeel::FaceRecognitionStatus::UnsupportedFeature);
    EXPECT_TRUE(processor.people().empty());
}

TEST(
    ProcessorTest, RemembersAndForgetsPeople
)
{
    auto [backend, processor] = makeFakeProcessor();

    processor.beginRememberingFace();
    EXPECT_TRUE(backend->rememberingFace);
    processor.cancelRememberingFace();
    EXPECT_FALSE(backend->rememberingFace);

    EXPECT_EQ(processor.people(), (std::vector<std::uint32_t>{1, 3}));
    EXPECT_FALSE(processor.forgetPerson(2));
    EXPECT_TRUE(processor.forgetPerson(1));
    EXPECT_EQ(processor.people(), std::vector<std::uint32_t>{3});
    processor.forgetEveryone();
    EXPECT_TRUE(processor.people().empty());

    EXPECT_TRUE(processor.savePeople("people.txt"));
    EXPECT_TRUE(processor.loadPeople("people.txt"));
    backend->peopleFileWorks = false;
    EXPECT_FALSE(processor.savePeople("people.txt"));
    EXPECT_FALSE(processor.loadPeople("people.txt"));
}

TEST(
    ProcessorTest, ForwardsHandTrackingSettings
)
{
    auto [backend, processor] = makeFakeProcessor();

    processor.setHandTrackingMaxHands(1);
    processor.setHandTrackingPointerArea({.x = 0.1F, .y = 0.2F, .width = 0.6F, .height = 0.5F});

    EXPECT_EQ(backend->handTrackingMaxHands, 1);
    EXPECT_FLOAT_EQ(backend->handTrackingPointerArea.width, 0.6F);
    EXPECT_EQ(
        errorStatus([&processor] -> void { processor.setHandTrackingMaxHands(3); }),
        ufeel::Status::InvalidArgument
    );
}

TEST(
    ProcessorTest, ReadsTheHeartRateVariabilityWhenTheSourceGivesIt
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_FALSE(processor.heartRate().variabilityMilliseconds.has_value());
    backend->variability = 41.0;
    EXPECT_FLOAT_EQ(processor.heartRate().variabilityMilliseconds.value_or(0.0F), 41.0F);
}

TEST(
    ProcessorTest, ListsAndSelectsCameras
)
{
    auto [backend, processor] = makeFakeProcessor();

    const auto cameras = processor.cameras();
    ASSERT_EQ(cameras.size(), 2U);
    EXPECT_EQ(cameras.at(0).name, "Webcam");
    EXPECT_TRUE(cameras.at(1).isInfrared);

    EXPECT_TRUE(processor.selectCamera(
        {.id = "/dev/video2", .width = 1280, .height = 720, .format = ufeel::CameraFormat::Mjpg}
    ));
    EXPECT_EQ(backend->selectedCamera.width, 1280);
    backend->selectCameraStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_FALSE(processor.selectCamera({.id = "missing"}));
    backend->selectCameraStatus = DataProcessorStatus::InvalidState;
    EXPECT_EQ(
        errorStatus([&processor] -> void { static_cast<void>(processor.selectCamera({})); }),
        ufeel::Status::InvalidState
    );
}

TEST(
    ProcessorTest, ReturnsUpdateStatuses
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_EQ(processor.update(ufeel::DetectionType::HeartRate), ufeel::Status::Ok);

    backend->updateStatus = DataProcessorStatus::UnsupportedFeature;
    EXPECT_EQ(processor.update(ufeel::DetectionType::HeartRate), ufeel::Status::UnsupportedFeature);

    backend->updateFrameStatus = DataProcessorStatus::FrameUnavailable;
    EXPECT_EQ(processor.updateFrame(), ufeel::Status::InvalidFrame);
}

TEST(
    ProcessorTest, UpdatesFromCallerFrames
)
{
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::Frame frame{
        .data = std::vector<std::uint8_t>(12, 0),
        .width = 2,
        .height = 2,
        .channels = 3,
        .stride = 6,
    };
    const ufeel::Frame truncated{
        .data = {1, 2},
        .width = 2,
        .height = 2,
        .channels = 3,
        .stride = 6,
    };

    EXPECT_EQ(processor.updateFromFrame(ufeel::DetectionType::Emotions, frame), ufeel::Status::Ok);
    EXPECT_EQ(
        processor.updateFromFrame(ufeel::DetectionType::Emotions, truncated),
        ufeel::Status::InvalidFrame
    );
}

TEST(
    ProcessorTest, CopiesTheLatestFrame
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->frame = cv::Mat(2, 3, CV_8UC3, cv::Scalar(1, 2, 3));

    ufeel::Frame frame;
    ASSERT_TRUE(processor.copyFrame(frame));
    EXPECT_EQ(processor.frameSize(), (ufeel::FrameSize{.width = 3, .height = 2}));
    EXPECT_EQ(frame.width, 3);
    EXPECT_EQ(frame.height, 2);
    EXPECT_EQ(frame.channels, 3);
    EXPECT_EQ(frame.stride, 9);
    EXPECT_EQ(
        frame.data,
        std::vector<std::uint8_t>({1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3, 1, 2, 3})
    );
}

TEST(
    ProcessorTest, CopiesTheLatestFrameAsBgra
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->frame = cv::Mat(1, 2, CV_8UC3, cv::Scalar(1, 2, 3));
    std::vector<std::uint8_t> pixels(8);

    ASSERT_TRUE(processor.copyFrameBgra(pixels, 8, {.width = 2, .height = 1}));
    EXPECT_EQ(pixels, std::vector<std::uint8_t>({1, 2, 3, 255, 1, 2, 3, 255}));
    EXPECT_FALSE(processor.copyFrameBgra(pixels, 4, {.width = 1, .height = 1}));
    EXPECT_THROW(
        static_cast<void>(processor.copyFrameBgra(pixels, 8, {.width = 2, .height = 2})),
        std::invalid_argument
    );
    EXPECT_THROW(
        static_cast<void>(processor.copyFrameBgra(pixels, 4, {.width = 2, .height = 1})),
        std::invalid_argument
    );
}

TEST(
    ProcessorTest, ReportsMissingFrames
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Frame frame;
    std::vector<std::uint8_t> pixels(4);

    EXPECT_EQ(processor.frameSize(), std::nullopt);
    EXPECT_FALSE(processor.copyFrame(frame));
    EXPECT_FALSE(processor.copyFrameBgra(pixels, 4, {.width = 1, .height = 1}));
}

TEST(
    ProcessorTest, ReadsEmotions
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->emotions = ::EmotionResult{
        .status = ::EmotionStatus::Valid,
        .emotions = {{"happy", 0.8F}, {"sad", 0.1F}},
    };

    const ufeel::EmotionResult emotions = processor.emotions();

    EXPECT_EQ(emotions.status, ufeel::EmotionStatus::Valid);
    EXPECT_EQ(emotions.scores.size(), 2U);
    EXPECT_FLOAT_EQ(emotions.scores.at("happy"), 0.8F);
    EXPECT_EQ(emotions.dominant(), ufeel::Emotion::Happy);
}

TEST(
    ProcessorTest, ReadsUnavailableEmotions
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->emotions = ::EmotionResult{.status = ::EmotionStatus::FaceUnavailable, .emotions = {}};

    const ufeel::EmotionResult emotions = processor.emotions();

    EXPECT_EQ(emotions.status, ufeel::EmotionStatus::FaceUnavailable);
    EXPECT_TRUE(emotions.scores.empty());
    EXPECT_FALSE(emotions.facePresent());
}

TEST(
    ProcessorTest, ReadsAFaceWithoutEmotion
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->emotions = ::EmotionResult{.status = ::EmotionStatus::NoEmotion, .emotions = {}};

    const ufeel::EmotionResult emotions = processor.emotions();

    EXPECT_EQ(emotions.status, ufeel::EmotionStatus::NoEmotion);
    EXPECT_TRUE(emotions.facePresent());
    EXPECT_FALSE(emotions.isValid());
    EXPECT_FALSE(emotions.dominant().has_value());
}

TEST(
    ProcessorTest, ReadsEyeTracking
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->eyeTracking.gazeX = -0.5F;
    backend->eyeTracking.eyeState = EyeStateTracked | EyeStateLeftClosed;
    backend->eyeTracking.blinkCount = 4;

    const ufeel::EyeTrackingResult eyeTracking = processor.eyeTracking();

    EXPECT_EQ(eyeTracking.status, ufeel::EyeTrackingStatus::Valid);
    EXPECT_FLOAT_EQ(eyeTracking.estimatedX, 0.2F);
    EXPECT_FLOAT_EQ(eyeTracking.estimatedY, 0.7F);
    EXPECT_FLOAT_EQ(eyeTracking.recordedX, 0.3F);
    EXPECT_FLOAT_EQ(eyeTracking.confidence, 0.9F);
    EXPECT_EQ(
        eyeTracking.directions, ufeel::EyeTrackingDirection::Left | ufeel::EyeTrackingDirection::Up
    );
    EXPECT_FLOAT_EQ(eyeTracking.gazeX, -0.5F);
    EXPECT_TRUE(eyeTracking.isTracked());
    EXPECT_FALSE(eyeTracking.areEyesClosed());
    EXPECT_EQ(eyeTracking.blinkCount, 4U);
}

TEST(
    ProcessorTest, ReadsUnknownBackendStatusesAsInternalErrors
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->eyeTracking.status = static_cast<::EyeTrackingStatus>(2);

    EXPECT_EQ(processor.eyeTracking().status, ufeel::EyeTrackingStatus::InternalError);
}

TEST(
    ProcessorTest, ReadsSpeechToText
)
{
    auto [backend, processor] = makeFakeProcessor();

    const ufeel::SpeechToTextResult speech = processor.speechToText();

    EXPECT_TRUE(speech.isValid());
    EXPECT_EQ(speech.text, "recognized");
}

TEST(
    ProcessorTest, ReadsHeartRate
)
{
    auto [backend, processor] = makeFakeProcessor();

    const ufeel::HeartRateResult heartRate = processor.heartRate();

    EXPECT_TRUE(heartRate.isValid());
    EXPECT_EQ(heartRate.bpm, 73U);
}

TEST(
    ProcessorTest, ThrowsWhenTheNativeLibraryFails
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->throwOnHeartRate = true;

    EXPECT_EQ(
        errorStatus([&processor] -> void { static_cast<void>(processor.heartRate()); }),
        ufeel::Status::InternalError
    );
}

TEST(
    ProcessorTest, ControlsSpeechToTextAndHeadWeight
)
{
    auto [backend, processor] = makeFakeProcessor();

    processor.setSpeechToTextEnabled(true);
    processor.setEyeTrackingHeadWeight(0.5F);

    EXPECT_TRUE(backend->speechEnabled);
    EXPECT_FLOAT_EQ(backend->headWeight, 0.5F);
    EXPECT_EQ(
        errorStatus([&processor] -> void { processor.setEyeTrackingHeadWeight(2.0F); }),
        ufeel::Status::InvalidArgument
    );
}

TEST(
    ProcessorTest, CorrectsAndResetsEyeTrackingDrift
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_TRUE(processor.correctEyeTrackingDrift(0.25F, 0.75F));
    EXPECT_FLOAT_EQ(backend->driftX, 0.25F);
    EXPECT_FLOAT_EQ(backend->driftY, 0.75F);

    backend->driftCorrected = false;
    EXPECT_FALSE(processor.correctEyeTrackingDrift(0.5F, 0.5F));
    EXPECT_EQ(
        errorStatus([&processor] -> void {
            static_cast<void>(processor.correctEyeTrackingDrift(2.0F, 0.5F));
        }),
        ufeel::Status::InvalidArgument
    );

    processor.resetEyeTrackingDriftCorrection();
    EXPECT_EQ(backend->driftResets, 1);
}

TEST(
    ProcessorTest, ListsAndSelectsMicrophones
)
{
    auto [backend, processor] = makeFakeProcessor();

    const auto microphones = processor.microphones();

    ASSERT_EQ(microphones.size(), 2U);
    EXPECT_EQ(microphones.at(1).id, "bluez_input.headset");
    EXPECT_EQ(microphones.at(1).name, "Headset");
    EXPECT_TRUE(microphones.at(1).isDefault);
    EXPECT_TRUE(processor.selectMicrophone("alsa_input.dmic"));
    EXPECT_EQ(backend->selectedMicrophone, "alsa_input.dmic");
    EXPECT_FALSE(processor.selectMicrophone("unplugged"));
    EXPECT_TRUE(processor.selectMicrophone(""));
    EXPECT_EQ(backend->selectedMicrophone, "");
}

TEST(
    ProcessorTest, ReportsMicrophoneChanges
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_FALSE(processor.haveMicrophonesChanged());
    backend->microphonesChanged = true;
    EXPECT_TRUE(processor.haveMicrophonesChanged());
}

TEST(
    ProcessorTest, TreatsMissingSpeechSupportAsNoMicrophones
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->microphonesStatus = DataProcessorStatus::UnsupportedFeature;

    EXPECT_TRUE(processor.microphones().empty());
    EXPECT_FALSE(processor.haveMicrophonesChanged());
}

TEST(
    ProcessorTest, DrivesEyeTrackingCalibration
)
{
    auto [backend, processor] = makeFakeProcessor();

    processor.beginEyeTrackingCalibration();
    processor.setEyeTrackingCalibrationTarget(0.1F, 0.9F);
    EXPECT_TRUE(processor.finishEyeTrackingCalibration());
    processor.cancelEyeTrackingCalibration();
    processor.clearEyeTrackingCalibration();

    backend->eyeTrackingCalibrationFinished = false;
    EXPECT_FALSE(processor.finishEyeTrackingCalibration());

    backend->eyeTrackingCalibrationTargetAccepted = false;
    EXPECT_EQ(
        errorStatus([&processor] -> void {
            processor.setEyeTrackingCalibrationTarget(0.5F, 0.5F);
        }),
        ufeel::Status::InvalidState
    );
}

TEST(
    ProcessorTest, ReadsEyeTrackingCalibrationProgressAndDiagnostics
)
{
    auto [backend, processor] = makeFakeProcessor();

    const ufeel::EyeTrackingCalibrationProgress progress =
        processor.eyeTrackingCalibrationProgress();
    const ufeel::EyeTrackingCalibrationDiagnostics diagnostics =
        processor.eyeTrackingCalibrationDiagnostics();

    EXPECT_EQ(progress.targetsWithEnoughSamples, 2);
    EXPECT_EQ(progress.targetCount, 3);
    EXPECT_EQ(progress.samplesForCurrentTarget, 4);
    EXPECT_EQ(progress.requiredSamplesPerTarget, 5);
    EXPECT_FALSE(progress.currentTargetComplete());
    EXPECT_EQ(
        diagnostics.failureReason, ufeel::EyeTrackingCalibrationFailureReason::InsufficientSamples
    );
    EXPECT_EQ(diagnostics.maximumRetainedSamples, 8);
    EXPECT_FLOAT_EQ(diagnostics.verticalSpan, 0.7F);
    EXPECT_TRUE(diagnostics.meanErrorExceeded);
    EXPECT_FALSE(diagnostics.maximumErrorExceeded);
    EXPECT_EQ(diagnostics.targetsWithInsufficientRetainedSamples, 4);
}

TEST(
    ProcessorTest, SavesAndLoadsEyeTrackingCalibrationProfiles
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_TRUE(processor.saveEyeTrackingCalibrationProfile("profile.txt"));
    EXPECT_TRUE(processor.loadEyeTrackingCalibrationProfile("profile.txt"));

    backend->eyeTrackingProfileSaved = false;
    backend->eyeTrackingProfileLoaded = false;
    EXPECT_FALSE(processor.saveEyeTrackingCalibrationProfile("profile.txt"));
    EXPECT_FALSE(processor.loadEyeTrackingCalibrationProfile("profile.txt"));
    EXPECT_THROW(
        static_cast<void>(processor.loadEyeTrackingCalibrationProfile("")), std::invalid_argument
    );
}

TEST(
    ProcessorTest, DrivesEmotionCalibration
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_TRUE(processor.beginEmotionCalibration());
    processor.setEmotionCalibrationTarget(ufeel::Emotion::Surprised);
    EXPECT_TRUE(processor.finishEmotionCalibration());
    processor.cancelEmotionCalibration();
    processor.clearEmotionCalibration();
    EXPECT_EQ(backend->emotionCalibrationTargets, (std::vector<std::string>{"Surprised"}));
    EXPECT_TRUE(backend->emotionCalibrationCleared);

    backend->emotionCalibrationFinished = false;
    EXPECT_FALSE(processor.finishEmotionCalibration());
    backend->emotionCalibrationSupported = false;
    EXPECT_FALSE(processor.beginEmotionCalibration());

    backend->emotionCalibrationTargetAccepted = false;
    EXPECT_EQ(
        errorStatus([&processor] -> void {
            processor.setEmotionCalibrationTarget(ufeel::Emotion::Happy);
        }),
        ufeel::Status::InvalidState
    );
}

TEST(
    ProcessorTest, ReadsEmotionCalibrationProgressAndDiagnostics
)
{
    auto [backend, processor] = makeFakeProcessor();

    const ufeel::EmotionCalibrationProgress progress = processor.emotionCalibrationProgress();
    const ufeel::EmotionCalibrationDiagnostics diagnostics =
        processor.emotionCalibrationDiagnostics();

    EXPECT_EQ(progress.targetsWithEnoughSamples, 3);
    EXPECT_EQ(progress.targetCount, 7);
    EXPECT_FALSE(progress.currentTargetComplete());
    EXPECT_EQ(
        diagnostics.failureReason, ufeel::EmotionCalibrationFailureReason::IndistinctExpressions
    );
    EXPECT_EQ(diagnostics.minimumSamples, 21);
    EXPECT_FLOAT_EQ(diagnostics.meanAccuracy, 0.42F);
    EXPECT_EQ(diagnostics.weakestTarget, 5);
    EXPECT_FLOAT_EQ(diagnostics.weakestTargetAccuracy, 0.1F);

    backend->emotionCalibrationDiagnostics.weakestTarget.reset();
    EXPECT_EQ(processor.emotionCalibrationDiagnostics().weakestTarget, std::nullopt);
}

TEST(
    ProcessorTest, SavesAndLoadsEmotionCalibrationProfiles
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_TRUE(processor.saveEmotionCalibrationProfile("profile.txt"));
    EXPECT_TRUE(processor.loadEmotionCalibrationProfile("profile.txt"));

    backend->emotionProfileSaved = false;
    backend->emotionProfileLoaded = false;
    EXPECT_FALSE(processor.saveEmotionCalibrationProfile("profile.txt"));
    EXPECT_FALSE(processor.loadEmotionCalibrationProfile("profile.txt"));
    EXPECT_THROW(
        static_cast<void>(processor.loadEmotionCalibrationProfile("")), std::invalid_argument
    );
}

TEST(
    ProcessorTest, ReadsEmotionProbabilitiesAndTheFaceBox
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->emotions.scores = {{"happy", 0.6F}, {"neutral", 0.4F}};
    backend->emotions.face = EmotionFaceBox{.x = 0.1F, .y = 0.2F, .width = 0.3F, .height = 0.4F};

    const auto emotions = processor.emotions();

    EXPECT_FLOAT_EQ(emotions.probabilities.at("happy"), 0.6F);
    EXPECT_FLOAT_EQ(emotions.probabilities.at("neutral"), 0.4F);
    ASSERT_TRUE(emotions.face.has_value());
    EXPECT_EQ(
        emotions.face.value(), (ufeel::FaceBox{.x = 0.1F, .y = 0.2F, .width = 0.3F, .height = 0.4F})
    );
}

TEST(
    ProcessorTest, ReadsTheAffectAndItsSource
)
{
    auto [backend, processor] = makeFakeProcessor();
    EXPECT_FALSE(processor.emotions().affect.has_value());

    backend->emotions.affect =
        Affect{.valence = -0.2F, .arousal = 0.8F, .source = AffectSource::Emotions};
    EXPECT_EQ(
        processor.emotions().affect,
        (ufeel::Affect{.valence = -0.2F, .arousal = 0.8F, .source = ufeel::AffectSource::Emotions})
    );

    backend->emotions.affect->source = AffectSource::Model;
    EXPECT_EQ(processor.emotions().affect.value().source, ufeel::AffectSource::Model);
}

TEST(
    ProcessorTest, ReportsTheSupportedFeatures
)
{
    auto [backend, processor] = makeFakeProcessor(ufeel::FrameSourceKind::Camera, Speech);

    EXPECT_EQ(
        processor.supportedFeatures(),
        ufeel::DetectionType::Emotions | ufeel::DetectionType::EyeTracking |
            ufeel::DetectionType::HeartRate | ufeel::DetectionType::HandTracking |
            ufeel::DetectionType::BodyTracking | ufeel::DetectionType::FaceRecognition
    );
}

TEST(
    ProcessorTest, ForwardsTheSpeechSettings
)
{
    auto [backend, processor] = makeFakeProcessor();

    EXPECT_TRUE(processor.setSpeechVocabulary({"open the door", "turn on the light"}));
    EXPECT_EQ(
        backend->speechVocabulary, (std::vector<std::string>{"open the door", "turn on the light"})
    );
    backend->speechVocabularyStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_FALSE(processor.setSpeechVocabulary({"qxzvwk"}));

    processor.setSpeechClearDelay(std::chrono::milliseconds(1500));
    EXPECT_EQ(backend->speechClearDelay, std::chrono::milliseconds(1500));
    EXPECT_THROW(
        processor.setSpeechClearDelay(std::chrono::milliseconds(-1)), std::invalid_argument
    );

    EXPECT_TRUE(processor.setSpeechModel("models/vosk-model-small-en-us-0.15"));
    EXPECT_EQ(backend->speechModelPath, "models/vosk-model-small-en-us-0.15");
    EXPECT_THROW(static_cast<void>(processor.setSpeechModel({})), std::invalid_argument);
    backend->speechModelStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_FALSE(processor.setSpeechModel("missing"));
    backend->speechModelStatus = DataProcessorStatus::UnsupportedFeature;
    EXPECT_THROW(static_cast<void>(processor.setSpeechModel("models/fr")), ufeel::Error);
}

TEST(
    ProcessorTest, MapsEveryLibraryEyeTrackingStatus
)
{
    auto [backend, processor] = makeFakeProcessor();
    const std::vector<std::pair<::EyeTrackingStatus, ufeel::EyeTrackingStatus>> statuses{
        {::EyeTrackingStatus::NotCalibrated, ufeel::EyeTrackingStatus::NotCalibrated},
        {::EyeTrackingStatus::FaceUnavailable, ufeel::EyeTrackingStatus::FaceUnavailable},
        {::EyeTrackingStatus::LowQuality, ufeel::EyeTrackingStatus::LowQuality},
        {::EyeTrackingStatus::Calibrating, ufeel::EyeTrackingStatus::Calibrating},
        {::EyeTrackingStatus::Valid, ufeel::EyeTrackingStatus::Valid},
        {::EyeTrackingStatus::Disabled, ufeel::EyeTrackingStatus::Disabled},
        {::EyeTrackingStatus::FrameUnavailable, ufeel::EyeTrackingStatus::FrameUnavailable},
    };

    for (const auto& [library, adapter] : statuses)
    {
        backend->eyeTracking.status = library;
        EXPECT_EQ(processor.eyeTracking().status, adapter);
    }
}

TEST(
    ProcessorTest, MapsEveryLibrarySpeechStatus
)
{
    auto [backend, processor] = makeFakeProcessor();
    const std::vector<std::pair<::SpeechToTextStatus, ufeel::SpeechToTextStatus>> statuses{
        {::SpeechToTextStatus::Disabled, ufeel::SpeechToTextStatus::Disabled},
        {::SpeechToTextStatus::NoSpeech, ufeel::SpeechToTextStatus::NoSpeech},
        {::SpeechToTextStatus::Valid, ufeel::SpeechToTextStatus::Valid},
        {static_cast<::SpeechToTextStatus>(200), ufeel::SpeechToTextStatus::InternalError},
    };

    for (const auto& [library, adapter] : statuses)
    {
        backend->speech.status = library;
        EXPECT_EQ(processor.speechToText().status, adapter);
    }
}

TEST(
    ProcessorTest, ReadsSpeechAndHeartRateThatAreNotBuilt
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->unsupportedFeatures = Speech | HeartRate;

    EXPECT_EQ(processor.speechToText().status, ufeel::SpeechToTextStatus::UnsupportedFeature);
    EXPECT_TRUE(processor.speechToText().text.empty());
    EXPECT_EQ(processor.heartRate().status, ufeel::HeartRateStatus::UnsupportedFeature);
}

TEST(
    ProcessorTest, MapsEveryLibraryHeartRateStatus
)
{
    auto [backend, processor] = makeFakeProcessor();
    const std::vector<std::pair<::HeartRateStatus, ufeel::HeartRateStatus>> statuses{
        {::HeartRateStatus::JsonParseError, ufeel::HeartRateStatus::JsonParseError},
        {::HeartRateStatus::JsonParseOutOfRange, ufeel::HeartRateStatus::JsonParseOutOfRange},
        {::HeartRateStatus::RequestFailed, ufeel::HeartRateStatus::RequestFailed},
        {::HeartRateStatus::Valid, ufeel::HeartRateStatus::Valid},
        {::HeartRateStatus::NoData, ufeel::HeartRateStatus::NoData},
        {::HeartRateStatus::WrongPairingCode, ufeel::HeartRateStatus::WrongPairingCode},
        {static_cast<::HeartRateStatus>(200), ufeel::HeartRateStatus::InternalError},
    };

    for (const auto& [library, adapter] : statuses)
    {
        backend->heartRate.status = library;
        EXPECT_EQ(processor.heartRate().status, adapter);
    }
}

TEST(
    ProcessorTest, ReadsAGestureOfALaterVersionAsNone
)
{
    auto [backend, processor] = makeFakeProcessor();
    Hand hand;
    hand.id = 1;
    hand.gesture = static_cast<HandGesture>(200);
    hand.lastSwipe = static_cast<HandSwipe>(200);
    backend->handTracking = {.status = HandTrackingStatus::Valid, .hands = {hand}};

    const auto result = processor.handTracking();

    ASSERT_EQ(result.hands.size(), 1U);
    EXPECT_EQ(result.hands.front().gesture, ufeel::HandGesture::None);
    EXPECT_EQ(result.hands.front().lastSwipe, ufeel::HandSwipe::None);
}
