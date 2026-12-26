#ifndef DATAPROCESSOR_HPP
#define DATAPROCESSOR_HPP

#include "BodyTracking/BodyTrackingResult.hpp"
#include "Emotions/EmotionCalibrationModel.hpp"
#include "Emotions/EmotionResult.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "HeartRate/HeartRateDetector.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "Utils/CameraList.hpp"
#include "Utils/CameraReader.hpp"
#include "Utils/FrameSource.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#if !defined(UFEEL_ENABLE_EMOTIONS) || !defined(UFEEL_ENABLE_EYE_TRACKING) ||                      \
    !defined(UFEEL_ENABLE_SPEECH_TO_TEXT) || !defined(UFEEL_ENABLE_HEART_RATE) ||                  \
    !defined(UFEEL_ENABLE_HAND_TRACKING) || !defined(UFEEL_ENABLE_BODY_TRACKING) ||                \
    !defined(UFEEL_ENABLE_FACE_RECOGNITION)
#error "Link ufeel_detection_library or ufeel_feature_flags to get the UFEEL_ENABLE_* definitions"
#endif

class EmotionDetector;
class SpeechToTextDetector;
class HeartRateSensorDetector;
class HandTrackingDetector;
class BodyTrackingDetector;
class FaceRecognitionDetector;

enum DetectionType : std::uint8_t // NOLINT(cppcoreguidelines-use-enum-class): unscoped bit flags
                                  // are part of the existing public API.
{
    None = 0U,
    Emotions = 1U << 0U,
    EyeTracking = 1U << 1U,
    Speech = 1U << 2U,
    HeartRate = 1U << 3U,
    HandTracking = 1U << 4U,
    BodyTracking = 1U << 5U,
    FaceRecognition = 1U << 6U,
};

enum class DataProcessorStatus : std::uint8_t
{
    Ok,
    InvalidFrame,
    FrameUnavailable,
    InvalidDetectionType,
    UnsupportedFeature,
    InvalidArgument,
    CameraUnavailable,
    InvalidState,
};

enum class SpeechToTextStatus : std::uint8_t
{
    Disabled,
    NoSpeech,
    Valid,
};

struct SpeechToTextResult
{
    SpeechToTextStatus status = SpeechToTextStatus::Disabled;
    std::string text;
};

struct DataProcessorDevices
{
    std::function<bool(cv::Mat&)> frameReader;
    FrameSource frameSource;
    std::unique_ptr<CameraDevice> camera;
    std::function<std::vector<CameraInfo>()> cameraLister;
    std::unique_ptr<AudioSource> audioSource;
    std::vector<std::unique_ptr<HeartRateSource>> heartRateSources;
};

constexpr auto hasDetection(
    std::uint32_t detectionType, DetectionType flag
) noexcept -> bool
{
    return (detectionType & static_cast<std::uint32_t>(flag)) != 0U;
}

class DataProcessor
{
public:

    DataProcessor(const std::string& modelDirectory, const std::string& speechModelPath);
    DataProcessor(
        const std::string& modelDirectory, const std::string& speechModelPath, int cameraIndex
    );
    DataProcessor(
        const std::string& modelDirectory,
        const std::string& speechModelPath,
        std::function<bool(cv::Mat&)> frameReader
    );
    DataProcessor(
        const std::string& modelDirectory,
        const std::string& speechModelPath,
        DataProcessorDevices devices
    );

    ~DataProcessor();

    DataProcessor(const DataProcessor&) = delete;
    auto operator=(const DataProcessor&) -> DataProcessor& = delete;

    DataProcessor(DataProcessor&&) = delete;
    auto operator=(DataProcessor&&) -> DataProcessor& = delete;

    [[nodiscard]] static auto isBuiltIn(uint32_t detectionType) -> bool;
    [[nodiscard]] auto isSupported(uint32_t detectionType) const -> bool;
    [[nodiscard]] auto supportedDetections() const -> uint32_t;

    [[nodiscard]] auto cameras() const -> std::vector<CameraInfo>;
    auto selectCamera(const std::string& id, int width, int height, CameraFormat format)
        -> DataProcessorStatus;

    auto updateFrame() -> DataProcessorStatus;
    auto setFrame(const cv::Mat& frame) -> DataProcessorStatus;
    [[nodiscard]] auto getFrame() const -> cv::Mat;

    auto updateFromFrame(uint32_t detectionType, const cv::Mat& image) -> DataProcessorStatus;
    auto update(uint32_t detectionType) -> DataProcessorStatus;
    auto updateFromCurrentFrame(uint32_t detectionType) -> DataProcessorStatus;

    auto updateEmotions() -> DataProcessorStatus;
    auto updateEmotionsFromFrame(const cv::Mat& frame) -> DataProcessorStatus;
    [[nodiscard]] auto getEmotions() const -> const EmotionResult&;
    [[nodiscard]] auto getEmotionsFromFrame(const cv::Mat& frame) const -> EmotionResult;

    auto updateEyeTracking() -> DataProcessorStatus;
    auto updateEyeTrackingFromFrame(const cv::Mat& frame) -> DataProcessorStatus;
    [[nodiscard]] auto getEyeTracking() const -> EyeTrackingResult;
    [[nodiscard]] auto getEyeTrackingFromFrame(const cv::Mat& frame) const -> EyeTrackingResult;

    auto updateSpeechToText() -> DataProcessorStatus;
    [[nodiscard]] auto getSpeechToText() const -> const SpeechToTextResult&;

    auto updateMicrophones() -> DataProcessorStatus;
    [[nodiscard]] auto getMicrophones() const -> const std::vector<Microphone>&;
    auto selectMicrophone(const std::string& id) -> DataProcessorStatus;
    auto updateMicrophonesChanged() -> DataProcessorStatus;
    [[nodiscard]] auto getMicrophonesChanged() const -> bool;

    auto updateHeartRate() -> DataProcessorStatus;
    [[nodiscard]] auto getHeartRate() const -> HeartRateResult;
    auto setHeartRatePairingCode(const std::string& code) -> DataProcessorStatus;
    [[nodiscard]] auto getHeartRateVariability() const -> std::optional<double>;

    auto updateHandTracking() -> DataProcessorStatus;
    auto updateHandTrackingFromFrame(const cv::Mat& frame) -> DataProcessorStatus;
    [[nodiscard]] auto getHandTracking() const -> const HandTrackingResult&;
    auto setHandTrackingMaxHands(int count) -> DataProcessorStatus;
    auto setHandTrackingPointerArea(const HandPointerArea& area) -> DataProcessorStatus;

    auto updateBodyTracking() -> DataProcessorStatus;
    auto updateBodyTrackingFromFrame(const cv::Mat& frame) -> DataProcessorStatus;
    [[nodiscard]] auto getBodyTracking() const -> const BodyTrackingResult&;

    auto updateFaceRecognition() -> DataProcessorStatus;
    auto updateFaceRecognitionFromFrame(const cv::Mat& frame) -> DataProcessorStatus;
    [[nodiscard]] auto getFaceRecognition() const -> const FaceRecognitionResult&;
    void beginRememberingFace();
    void cancelRememberingFace();
    [[nodiscard]] auto getPeople() const -> std::vector<std::uint32_t>;
    [[nodiscard]] auto forgetPerson(std::uint32_t personId) -> bool;
    void forgetEveryone();
    [[nodiscard]] auto savePeople(const std::string& path) const -> bool;
    [[nodiscard]] auto loadPeople(const std::string& path) -> bool;

    void beginEyeTrackingCalibration();
    [[nodiscard]] auto setEyeTrackingCalibrationTarget(float x, float y) -> bool;
    [[nodiscard]] auto finishEyeTrackingCalibration() -> bool;
    void cancelEyeTrackingCalibration();
    void clearEyeTrackingCalibration();
    void setEyeTrackingHeadWeight(float weight);
    [[nodiscard]] auto correctEyeTrackingDrift(float x, float y) -> bool;
    void resetEyeTrackingDriftCorrection();
    [[nodiscard]] auto getEyeTrackingCalibrationProgress() const -> EyeTrackingCalibrationProgress;
    [[nodiscard]] auto getEyeTrackingCalibrationDiagnostics() const
        -> EyeTrackingCalibrationDiagnostics;
    [[nodiscard]] auto saveEyeTrackingCalibrationProfile(const std::string& path) const -> bool;
    [[nodiscard]] auto loadEyeTrackingCalibrationProfile(const std::string& path) -> bool;

    [[nodiscard]] auto beginEmotionCalibration() -> bool;
    [[nodiscard]] auto setEmotionCalibrationTarget(const std::string& emotion) -> bool;
    [[nodiscard]] auto finishEmotionCalibration() -> bool;
    void cancelEmotionCalibration();
    void clearEmotionCalibration();
    [[nodiscard]] auto getEmotionCalibrationProgress() const -> EmotionCalibrationProgress;
    [[nodiscard]] auto getEmotionCalibrationDiagnostics() const -> EmotionCalibrationDiagnostics;
    [[nodiscard]] auto saveEmotionCalibrationProfile(const std::string& path) const -> bool;
    [[nodiscard]] auto loadEmotionCalibrationProfile(const std::string& path) -> bool;

    void toggleSpeechToText(bool state);
    auto setSpeechVocabulary(const std::vector<std::string>& phrases) -> DataProcessorStatus;
    auto setSpeechClearDelay(std::chrono::milliseconds delay) -> DataProcessorStatus;
    auto setSpeechModel(const std::string& modelPath) -> DataProcessorStatus;
    auto setSpeechEndpointer(const SpeechEndpointer& endpointer) -> DataProcessorStatus;
    /** Ok with a value when an utterance event was queued, Ok without one when none is. */
    auto pollSpeechUtterance(std::optional<SpeechUtterance>& utterance) -> DataProcessorStatus;
    auto isSpeechWordKnown(const std::string& word, bool& known) const -> DataProcessorStatus;

private:

    [[nodiscard]] auto validateDetectionType(uint32_t detectionType) const -> DataProcessorStatus;
    [[nodiscard]] auto captureFrame() -> DataProcessorStatus;
    [[nodiscard]] auto currentFrame() const -> const cv::Mat&;
    void releaseFrame();
    void markFrameUnavailable(uint32_t detectionType);
    void processCurrentFrame(uint32_t detectionType);
    void recognizeFace();
    void followFace(const std::optional<cv::Rect2f>& face);
    void stopFollowingLostFace();

    std::unique_ptr<CameraReader> camera_;
    std::function<std::vector<CameraInfo>()> cameraLister_;
    int cameraIndex_ = 0;
    std::function<FrameRead()> grabFrame_;
    std::function<bool(cv::Mat&)> decodeFrame_;
    mutable cv::Mat frame_;
    mutable bool isFrameEncoded_ = false;

    EmotionResult emotions_;
    EyeTrackingResult eyeTracking_;
    SpeechToTextResult speechToText_;
    std::vector<Microphone> microphones_;
    bool microphonesChanged_ = false;
    HeartRateResult heartRate_{};
    HandTrackingResult handTracking_;
    BodyTrackingResult bodyTracking_;
    FaceRecognitionResult faceRecognition_;
    std::optional<std::chrono::steady_clock::time_point> followedAt_;
    bool speechToTextEnabled_ = false;
    std::uint32_t supportedDetections_;
    bool externalFrames_ = false;

#if UFEEL_ENABLE_EMOTIONS
    std::unique_ptr<EmotionDetector> emotionDetector_;
#endif
#if UFEEL_ENABLE_EYE_TRACKING
    std::unique_ptr<EyeTrackingDetector> eyeTrackingDetector_;
#endif
#if UFEEL_ENABLE_SPEECH_TO_TEXT
    std::unique_ptr<SpeechToTextDetector> speechToTextDetector_;
#endif
#if UFEEL_ENABLE_HEART_RATE
    std::vector<std::unique_ptr<HeartRateSource>> heartRateSources_;
    std::string heartRatePairingCode_;
    std::unique_ptr<HeartRateSensorDetector> heartRateSensorDetector_;
#endif
#if UFEEL_ENABLE_HAND_TRACKING
    std::unique_ptr<HandTrackingDetector> handTrackingDetector_;
#endif
#if UFEEL_ENABLE_BODY_TRACKING
    std::unique_ptr<BodyTrackingDetector> bodyTrackingDetector_;
#endif
#if UFEEL_ENABLE_FACE_RECOGNITION
    std::unique_ptr<FaceRecognitionDetector> faceRecognitionDetector_;
#endif
};

#endif // DATAPROCESSOR_HPP
