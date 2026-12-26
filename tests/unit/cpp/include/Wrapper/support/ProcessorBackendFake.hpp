#ifndef WRAPPER_SUPPORT_PROCESSORBACKENDFAKE_HPP
#define WRAPPER_SUPPORT_PROCESSORBACKENDFAKE_HPP

#include "BodyTracking/BodyTrackingResult.hpp"
#include "DataProcessor.hpp"
#include "Emotions/EmotionCalibrationModel.hpp"
#include "Emotions/EmotionResult.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "internal/UFeelProcessor.hpp"
#include "opencv2/core/mat.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

class ProcessorBackendFake final : public ufeel::internal::ProcessorBackend
{
public:

    std::uint32_t unsupportedFeatures = None;
    DataProcessorStatus updateStatus = DataProcessorStatus::Ok;
    DataProcessorStatus updateFrameStatus = DataProcessorStatus::Ok;
    std::chrono::milliseconds updateFrameDelay{0};
    std::atomic<int> updateFrameCalls = 0;
    DataProcessorStatus setFrameStatus = DataProcessorStatus::Ok;
    DataProcessorStatus emotionStatus = DataProcessorStatus::Ok;
    DataProcessorStatus eyeTrackingStatus = DataProcessorStatus::Ok;
    DataProcessorStatus speechStatus = DataProcessorStatus::Ok;
    DataProcessorStatus heartRateStatus = DataProcessorStatus::Ok;
    DataProcessorStatus handTrackingStatus = DataProcessorStatus::Ok;
    DataProcessorStatus bodyTrackingStatus = DataProcessorStatus::Ok;

    cv::Mat frame;
    EmotionResult emotions{.status = EmotionStatus::Valid, .emotions = {{"joy", 0.75F}}};
    EmotionResult frameEmotions = emotions;
    EyeTrackingResult eyeTracking{
        .x = 0.2F,
        .y = 0.7F,
        .recordedX = 0.3F,
        .recordedY = 0.6F,
        .confidence = 0.9F,
        .directions = EyeTrackingLeft | EyeTrackingUp,
        .status = EyeTrackingStatus::Valid,
    };
    EyeTrackingResult frameEyeTracking = eyeTracking;
    SpeechToTextResult speech{.status = SpeechToTextStatus::Valid, .text = "recognized"};
    DataProcessorStatus microphonesStatus = DataProcessorStatus::Ok;
    std::vector<Microphone> microphones{
        {.id = "alsa_input.dmic", .name = "Digital Microphone"},
        {.id = "bluez_input.headset", .name = "Headset", .isDefault = true},
    };
    std::string selectedMicrophone = "none";
    bool microphonesChanged = false;
    HeartRateResult heartRate{.bpm = 73, .status = HeartRateStatus::Valid};
    HandTrackingResult handTracking{.status = HandTrackingStatus::Valid, .hands = {Hand{.id = 1}}};
    int handTrackingMaxHands = static_cast<int>(HAND_MAX_COUNT);
    HandPointerArea handTrackingPointerArea;
    BodyTrackingResult bodyTracking{.status = BodyTrackingStatus::Valid};
    DataProcessorStatus faceRecognitionStatus = DataProcessorStatus::Ok;
    FaceRecognitionResult faceRecognition{.status = FaceRecognitionStatus::Valid, .personId = 1};
    std::vector<std::uint32_t> people{1, 3};
    bool peopleFileWorks = true;
    std::string peoplePath;
    bool rememberingFace = false;
    std::string pairingCode;
    std::optional<double> variability;
    std::vector<CameraInfo> cameraList{
        {.id = "/dev/v4l/by-id/usb-Webcam-video-index0",
         .name = "Webcam",
         .path = "/dev/video2",
         .isDefault = true},
        {.id = "/dev/video0", .name = "IR Camera", .path = "/dev/video0", .infrared = true},
    };
    CameraSettings selectedCamera;
    DataProcessorStatus selectCameraStatus = DataProcessorStatus::Ok;
    EyeTrackingCalibrationProgress eyeTrackingCalibrationProgress{
        .targetsWithEnoughSamples = 2,
        .targetCount = 3,
        .samplesForCurrentTarget = 4,
        .requiredSamplesPerTarget = 5,
    };
    EyeTrackingCalibrationDiagnostics eyeTrackingCalibrationDiagnostics{
        .failureReason = EyeTrackingCalibrationFailureReason::InsufficientSamples,
        .inputTargetCount = 3,
        .targetsWithEnoughRawSamples = 2,
        .targetsWithEnoughRetainedSamples = 1,
        .validTargetCount = 1,
        .minimumRetainedSamples = 4,
        .maximumRetainedSamples = 8,
        .horizontalSpan = 0.6,
        .verticalSpan = 0.7,
        .meanCrossValidationError = 0.1,
        .maximumCrossValidationError = 0.2,
        .crossValidationTargetsEvaluated = 2,
        .meanErrorExceeded = true,
        .maximumErrorExceeded = false,
        .regressionFailures = 1,
        .invalidTargetCount = 2,
        .targetsWithInsufficientRawSamples = 3,
        .targetsWithInsufficientRetainedSamples = 4,
    };

    EmotionCalibrationProgress emotionCalibrationProgress{
        .targetsWithEnoughSamples = 3,
        .targetCount = 7,
        .samplesForCurrentTarget = 12,
        .requiredSamplesPerTarget = 20,
    };
    EmotionCalibrationDiagnostics emotionCalibrationDiagnostics{
        .failureReason = EmotionCalibrationFailureReason::IndistinctExpressions,
        .targetCount = 7,
        .targetsWithEnoughSamples = 7,
        .minimumSamples = 21,
        .maximumSamples = 56,
        .meanAccuracy = 0.42,
        .weakestTarget = 5,
        .weakestTargetAccuracy = 0.1,
    };
    std::vector<std::string> emotionCalibrationTargets;
    bool emotionCalibrationBegun = false;
    bool emotionCalibrationSupported = true;
    bool emotionCalibrationTargetAccepted = true;
    bool emotionCalibrationFinished = true;
    bool emotionCalibrationCleared = false;
    bool emotionProfileSaved = true;
    bool emotionProfileLoaded = true;
    bool throwOnEmotionCalibration = false;

    bool eyeTrackingCalibrationTargetAccepted = true;
    bool eyeTrackingCalibrationFinished = true;
    bool eyeTrackingProfileSaved = true;
    bool eyeTrackingProfileLoaded = true;
    bool speechEnabled = false;
    bool throwOnUpdate = false;
    bool throwUnknownOnUpdate = false;
    bool throwOnFrame = false;
    bool throwOnEmotion = false;
    bool throwOnEyeTracking = false;
    bool throwOnSpeech = false;
    bool throwOnHeartRate = false;
    bool throwOnHandTracking = false;
    bool throwOnBodyTracking = false;
    std::vector<std::string> speechVocabulary;
    DataProcessorStatus speechVocabularyStatus = DataProcessorStatus::Ok;
    std::chrono::milliseconds speechClearDelay{-1};
    std::string speechModelPath;
    DataProcessorStatus speechModelStatus = DataProcessorStatus::Ok;
    std::optional<SpeechEndpointer> speechEndpointer;
    DataProcessorStatus speechEndpointerStatus = DataProcessorStatus::Ok;
    std::deque<SpeechUtterance> speechUtterances;
    DataProcessorStatus speechUtteranceStatus = DataProcessorStatus::Ok;
    std::vector<std::string> knownSpeechWords;
    DataProcessorStatus speechWordStatus = DataProcessorStatus::Ok;
    bool throwOnEyeTrackingCalibration = false;
    float headWeight = -1.0F;
    bool driftCorrected = true;
    float driftX = -1.0F;
    float driftY = -1.0F;
    int driftResets = 0;
    bool throwUnknownOnEyeTrackingCalibration = false;

    [[nodiscard]] auto isSupported(
        std::uint32_t detectionType
    ) const -> bool override
    {
        return (detectionType & unsupportedFeatures) == 0;
    }

    [[nodiscard]] auto supportedDetections() const -> std::uint32_t override
    {
        constexpr std::uint32_t all = Emotions | EyeTracking | Speech | HeartRate | HandTracking |
                                      BodyTracking | FaceRecognition;
        return all & ~unsupportedFeatures;
    }

    auto setSpeechVocabulary(
        const std::vector<std::string>& phrases
    ) -> DataProcessorStatus override
    {
        speechVocabulary = phrases;
        return speechVocabularyStatus;
    }

    auto setSpeechClearDelay(
        std::chrono::milliseconds delay
    ) -> DataProcessorStatus override
    {
        speechClearDelay = delay;
        return DataProcessorStatus::Ok;
    }

    auto setSpeechModel(
        const std::string& modelPath
    ) -> DataProcessorStatus override
    {
        speechModelPath = modelPath;
        return speechModelStatus;
    }

    auto setSpeechEndpointer(
        const SpeechEndpointer& endpointer
    ) -> DataProcessorStatus override
    {
        speechEndpointer = endpointer;
        return speechEndpointerStatus;
    }

    auto pollSpeechUtterance(
        std::optional<SpeechUtterance>& utterance
    ) -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnSpeech);
        utterance.reset();
        if (speechUtteranceStatus != DataProcessorStatus::Ok || speechUtterances.empty())
        {
            return speechUtteranceStatus;
        }
        utterance = std::move(speechUtterances.front());
        speechUtterances.pop_front();
        return DataProcessorStatus::Ok;
    }

    auto isSpeechWordKnown(
        const std::string& word, bool& known
    ) const -> DataProcessorStatus override
    {
        known = std::ranges::find(knownSpeechWords, word) != knownSpeechWords.end();
        return speechWordStatus;
    }

    auto update(
        std::uint32_t detectionType
    ) -> DataProcessorStatus override
    {
        static_cast<void>(detectionType);
        if (throwOnUpdate)
        {
            throw std::runtime_error("fake update failure");
        }
        if (throwUnknownOnUpdate)
        {
            throw 1;
        }
        return updateStatus;
    }

    auto updateFromFrame(
        std::uint32_t detectionType, const cv::Mat& inputFrame
    ) -> DataProcessorStatus override
    {
        static_cast<void>(detectionType);
        static_cast<void>(inputFrame);
        return updateStatus;
    }

    auto updateFromCurrentFrame(
        std::uint32_t detectionType
    ) -> DataProcessorStatus override
    {
        if (hasDetection(detectionType, Emotions) || hasDetection(detectionType, EyeTracking))
        {
            if (frame.empty())
            {
                return DataProcessorStatus::FrameUnavailable;
            }
        }
        return updateStatus;
    }

    [[nodiscard]] auto cameras() const -> std::vector<CameraInfo> override
    {
        return cameraList;
    }

    auto selectCamera(
        const std::string& id, int width, int height, CameraFormat format
    ) -> DataProcessorStatus override
    {
        selectedCamera =
            CameraSettings{.path = id, .width = width, .height = height, .format = format};
        return selectCameraStatus;
    }

    auto updateFrame() -> DataProcessorStatus override
    {
        ++updateFrameCalls;
        std::this_thread::sleep_for(updateFrameDelay);
        return updateFrameStatus;
    }

    auto setFrame(
        const cv::Mat& value
    ) -> DataProcessorStatus override
    {
        if (setFrameStatus == DataProcessorStatus::Ok)
        {
            frame = value.clone();
        }
        return setFrameStatus;
    }

    [[nodiscard]] auto getFrame() const -> cv::Mat override
    {
        throwIfEnabled(throwOnFrame);
        return frame;
    }

    auto updateEmotions() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnEmotion);
        return emotionStatus;
    }

    auto updateEmotionsFromFrame(
        const cv::Mat& inputFrame
    ) -> DataProcessorStatus override
    {
        static_cast<void>(inputFrame);
        throwIfEnabled(throwOnEmotion);
        return emotionStatus;
    }

    [[nodiscard]] auto getEmotions() const -> const EmotionResult& override
    {
        throwIfEnabled(throwOnEmotion);
        return emotions;
    }

    [[nodiscard]] auto getEmotionsFromFrame(
        const cv::Mat& inputFrame
    ) const -> EmotionResult override
    {
        static_cast<void>(inputFrame);
        throwIfEnabled(throwOnEmotion);
        return frameEmotions;
    }

    auto updateEyeTracking() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnEyeTracking);
        return eyeTrackingStatus;
    }

    auto updateEyeTrackingFromFrame(
        const cv::Mat& inputFrame
    ) -> DataProcessorStatus override
    {
        static_cast<void>(inputFrame);
        throwIfEnabled(throwOnEyeTracking);
        return eyeTrackingStatus;
    }

    [[nodiscard]] auto getEyeTracking() const -> EyeTrackingResult override
    {
        throwIfEnabled(throwOnEyeTracking);
        return eyeTracking;
    }

    [[nodiscard]] auto getEyeTrackingFromFrame(
        const cv::Mat& inputFrame
    ) const -> EyeTrackingResult override
    {
        static_cast<void>(inputFrame);
        throwIfEnabled(throwOnEyeTracking);
        return frameEyeTracking;
    }

    auto updateSpeechToText() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnSpeech);
        return speechStatus;
    }

    [[nodiscard]] auto getSpeechToText() const -> const SpeechToTextResult& override
    {
        throwIfEnabled(throwOnSpeech);
        return speech;
    }

    void toggleSpeechToText(
        bool enabled
    ) override
    {
        speechEnabled = enabled;
    }

    auto updateMicrophones() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnSpeech);
        return microphonesStatus;
    }

    [[nodiscard]] auto getMicrophones() const -> const std::vector<Microphone>& override
    {
        return microphones;
    }

    auto selectMicrophone(
        const std::string& id
    ) -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnSpeech);
        if (microphonesStatus != DataProcessorStatus::Ok)
        {
            return microphonesStatus;
        }
        if (!id.empty() && std::ranges::find(microphones, id, &Microphone::id) == microphones.end())
        {
            return DataProcessorStatus::InvalidArgument;
        }
        selectedMicrophone = id;
        return DataProcessorStatus::Ok;
    }

    auto updateMicrophonesChanged() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnSpeech);
        return microphonesStatus;
    }

    [[nodiscard]] auto getMicrophonesChanged() const -> bool override
    {
        return microphonesChanged;
    }

    auto updateHeartRate() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnHeartRate);
        return heartRateStatus;
    }

    [[nodiscard]] auto getHeartRate() const -> HeartRateResult override
    {
        throwIfEnabled(throwOnHeartRate);
        return heartRate;
    }

    [[nodiscard]] auto getHeartRateVariability() const -> std::optional<double> override
    {
        return variability;
    }

    auto setHeartRatePairingCode(
        const std::string& code
    ) -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnHeartRate);
        pairingCode = code;
        return heartRateStatus;
    }

    auto updateHandTracking() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnHandTracking);
        return handTrackingStatus;
    }

    auto updateHandTrackingFromFrame(
        const cv::Mat& inputFrame
    ) -> DataProcessorStatus override
    {
        static_cast<void>(inputFrame);
        throwIfEnabled(throwOnHandTracking);
        return handTrackingStatus;
    }

    [[nodiscard]] auto getHandTracking() const -> HandTrackingResult override
    {
        throwIfEnabled(throwOnHandTracking);
        return handTracking;
    }

    auto setHandTrackingMaxHands(
        int count
    ) -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnHandTracking);
        if (count < 1 || std::cmp_greater(count, HAND_MAX_COUNT))
        {
            return DataProcessorStatus::InvalidArgument;
        }
        handTrackingMaxHands = count;
        return handTrackingStatus;
    }

    auto setHandTrackingPointerArea(
        const HandPointerArea& area
    ) -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnHandTracking);
        handTrackingPointerArea = area;
        return handTrackingStatus;
    }

    auto updateBodyTracking() -> DataProcessorStatus override
    {
        throwIfEnabled(throwOnBodyTracking);
        return bodyTrackingStatus;
    }

    auto updateBodyTrackingFromFrame(
        const cv::Mat& inputFrame
    ) -> DataProcessorStatus override
    {
        static_cast<void>(inputFrame);
        throwIfEnabled(throwOnBodyTracking);
        return bodyTrackingStatus;
    }

    [[nodiscard]] auto getBodyTracking() const -> BodyTrackingResult override
    {
        throwIfEnabled(throwOnBodyTracking);
        return bodyTracking;
    }

    auto updateFaceRecognition() -> DataProcessorStatus override
    {
        return faceRecognitionStatus;
    }

    auto updateFaceRecognitionFromFrame(
        const cv::Mat& frame
    ) -> DataProcessorStatus override
    {
        static_cast<void>(frame);
        return faceRecognitionStatus;
    }

    [[nodiscard]] auto getFaceRecognition() const -> FaceRecognitionResult override
    {
        return faceRecognition;
    }

    void beginRememberingFace() override
    {
        rememberingFace = true;
    }

    void cancelRememberingFace() override
    {
        rememberingFace = false;
    }

    [[nodiscard]] auto getPeople() const -> std::vector<std::uint32_t> override
    {
        return people;
    }

    [[nodiscard]] auto forgetPerson(
        std::uint32_t personId
    ) -> bool override
    {
        return std::erase(people, personId) > 0;
    }

    void forgetEveryone() override
    {
        people.clear();
    }

    [[nodiscard]] auto savePeople(
        const std::string& path
    ) const -> bool override
    {
        return peopleFileWorks && !path.empty();
    }

    [[nodiscard]] auto loadPeople(
        const std::string& path
    ) -> bool override
    {
        peoplePath = path;
        return peopleFileWorks;
    }

    void beginEyeTrackingCalibration() override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
    }

    [[nodiscard]] auto setEyeTrackingCalibrationTarget(
        float targetX, float targetY
    ) -> bool override
    {
        static_cast<void>(targetX);
        static_cast<void>(targetY);
        throwIfEnabled(throwOnEyeTrackingCalibration);
        return eyeTrackingCalibrationTargetAccepted;
    }

    [[nodiscard]] auto finishEyeTrackingCalibration() -> bool override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
        return eyeTrackingCalibrationFinished;
    }

    void clearEyeTrackingCalibration() override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
    }

    void cancelEyeTrackingCalibration() override
    {
        if (throwUnknownOnEyeTrackingCalibration)
        {
            throw 1;
        }
        throwIfEnabled(throwOnEyeTrackingCalibration);
    }

    void setEyeTrackingHeadWeight(
        float weight
    ) override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
        headWeight = weight;
    }

    [[nodiscard]] auto correctEyeTrackingDrift(
        float x, float y
    ) -> bool override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
        driftX = x;
        driftY = y;
        return driftCorrected;
    }

    void resetEyeTrackingDriftCorrection() override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
        ++driftResets;
    }

    [[nodiscard]] auto getEyeTrackingCalibrationProgress() const
        -> EyeTrackingCalibrationProgress override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
        return eyeTrackingCalibrationProgress;
    }

    [[nodiscard]] auto getEyeTrackingCalibrationDiagnostics() const
        -> EyeTrackingCalibrationDiagnostics override
    {
        throwIfEnabled(throwOnEyeTrackingCalibration);
        return eyeTrackingCalibrationDiagnostics;
    }

    [[nodiscard]] auto saveEyeTrackingCalibrationProfile(
        const std::string& path
    ) const -> bool override
    {
        static_cast<void>(path);
        throwIfEnabled(throwOnEyeTrackingCalibration);
        return eyeTrackingProfileSaved;
    }

    [[nodiscard]] auto loadEyeTrackingCalibrationProfile(
        const std::string& path
    ) -> bool override
    {
        static_cast<void>(path);
        throwIfEnabled(throwOnEyeTrackingCalibration);
        return eyeTrackingProfileLoaded;
    }

    [[nodiscard]] auto beginEmotionCalibration() -> bool override
    {
        throwIfEnabled(throwOnEmotionCalibration);
        emotionCalibrationBegun = emotionCalibrationSupported;
        emotionCalibrationTargets.clear();
        return emotionCalibrationSupported;
    }

    [[nodiscard]] auto setEmotionCalibrationTarget(
        const std::string& emotion
    ) -> bool override
    {
        throwIfEnabled(throwOnEmotionCalibration);
        if (!emotionCalibrationTargetAccepted)
        {
            return false;
        }
        emotionCalibrationTargets.push_back(emotion);
        return true;
    }

    [[nodiscard]] auto finishEmotionCalibration() -> bool override
    {
        throwIfEnabled(throwOnEmotionCalibration);
        emotionCalibrationBegun = false;
        return emotionCalibrationFinished;
    }

    void cancelEmotionCalibration() override
    {
        throwIfEnabled(throwOnEmotionCalibration);
        emotionCalibrationBegun = false;
    }

    void clearEmotionCalibration() override
    {
        throwIfEnabled(throwOnEmotionCalibration);
        emotionCalibrationCleared = true;
    }

    [[nodiscard]] auto getEmotionCalibrationProgress() const -> EmotionCalibrationProgress override
    {
        throwIfEnabled(throwOnEmotionCalibration);
        return emotionCalibrationProgress;
    }

    [[nodiscard]] auto getEmotionCalibrationDiagnostics() const
        -> EmotionCalibrationDiagnostics override
    {
        throwIfEnabled(throwOnEmotionCalibration);
        return emotionCalibrationDiagnostics;
    }

    [[nodiscard]] auto saveEmotionCalibrationProfile(
        const std::string& path
    ) const -> bool override
    {
        static_cast<void>(path);
        throwIfEnabled(throwOnEmotionCalibration);
        return emotionProfileSaved;
    }

    [[nodiscard]] auto loadEmotionCalibrationProfile(
        const std::string& path
    ) -> bool override
    {
        static_cast<void>(path);
        throwIfEnabled(throwOnEmotionCalibration);
        return emotionProfileLoaded;
    }

private:

    static void throwIfEnabled(
        bool enabled
    )
    {
        if (enabled)
        {
            throw std::runtime_error("fake processor failure");
        }
    }
};

#endif // WRAPPER_SUPPORT_PROCESSORBACKENDFAKE_HPP
