#ifndef INTERNAL_UFEELPROCESSOR_HPP
#define INTERNAL_UFEELPROCESSOR_HPP

#include "BodyTracking/BodyTrackingResult.hpp"
#include "DataProcessor.hpp"
#include "Emotions/EmotionCalibrationModel.hpp"
#include "ErrorHandling.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "Utils/CameraList.hpp"
#include "Utils/FrameSource.hpp"
#include "WrapperAllocator.hpp"
#include "opencv2/core/mat.hpp"
#include "ufeel.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ufeel::internal
{

class ProcessorBackend
{
public:

    ProcessorBackend() = default;
    virtual ~ProcessorBackend() = default;
    ProcessorBackend(const ProcessorBackend&) = delete;
    auto operator=(const ProcessorBackend&) -> ProcessorBackend& = delete;
    ProcessorBackend(ProcessorBackend&&) = delete;
    auto operator=(ProcessorBackend&&) -> ProcessorBackend& = delete;

    [[nodiscard]] virtual auto isSupported(std::uint32_t detectionType) const -> bool = 0;
    [[nodiscard]] virtual auto supportedDetections() const -> std::uint32_t = 0;
    virtual auto update(std::uint32_t detectionType) -> DataProcessorStatus = 0;
    virtual auto updateFromFrame(std::uint32_t detectionType, const cv::Mat& frame)
        -> DataProcessorStatus = 0;
    virtual auto updateFromCurrentFrame(std::uint32_t detectionType) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto cameras() const -> std::vector<CameraInfo> = 0;
    virtual auto selectCamera(const std::string& id, int width, int height, CameraFormat format)
        -> DataProcessorStatus = 0;
    virtual auto updateFrame() -> DataProcessorStatus = 0;
    virtual auto setFrame(const cv::Mat& frame) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getFrame() const -> cv::Mat = 0;

    virtual auto updateEmotions() -> DataProcessorStatus = 0;
    virtual auto updateEmotionsFromFrame(const cv::Mat& frame) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getEmotions() const -> const EmotionResult& = 0;
    [[nodiscard]] virtual auto getEmotionsFromFrame(const cv::Mat& frame) const
        -> EmotionResult = 0;

    virtual auto updateEyeTracking() -> DataProcessorStatus = 0;
    virtual auto updateEyeTrackingFromFrame(const cv::Mat& frame) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getEyeTracking() const -> EyeTrackingResult = 0;
    [[nodiscard]] virtual auto getEyeTrackingFromFrame(const cv::Mat& frame) const
        -> EyeTrackingResult = 0;

    virtual auto updateSpeechToText() -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getSpeechToText() const -> const SpeechToTextResult& = 0;
    virtual void toggleSpeechToText(bool enabled) = 0;
    virtual auto setSpeechVocabulary(const std::vector<std::string>& phrases)
        -> DataProcessorStatus = 0;
    virtual auto setSpeechClearDelay(std::chrono::milliseconds delay) -> DataProcessorStatus = 0;
    virtual auto setSpeechModel(const std::string& modelPath) -> DataProcessorStatus = 0;
    virtual auto setSpeechEndpointer(const SpeechEndpointer& endpointer) -> DataProcessorStatus = 0;
    virtual auto pollSpeechUtterance(std::optional<SpeechUtterance>& utterance)
        -> DataProcessorStatus = 0;
    virtual auto isSpeechWordKnown(const std::string& word, bool& known) const
        -> DataProcessorStatus = 0;
    virtual auto updateMicrophones() -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getMicrophones() const -> const std::vector<Microphone>& = 0;
    virtual auto selectMicrophone(const std::string& id) -> DataProcessorStatus = 0;
    virtual auto updateMicrophonesChanged() -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getMicrophonesChanged() const -> bool = 0;

    virtual auto updateHeartRate() -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getHeartRate() const -> HeartRateResult = 0;
    virtual auto setHeartRatePairingCode(const std::string& code) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getHeartRateVariability() const -> std::optional<double> = 0;

    virtual auto updateHandTracking() -> DataProcessorStatus = 0;
    virtual auto updateHandTrackingFromFrame(const cv::Mat& frame) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getHandTracking() const -> HandTrackingResult = 0;
    virtual auto setHandTrackingMaxHands(int count) -> DataProcessorStatus = 0;
    virtual auto setHandTrackingPointerArea(const HandPointerArea& area) -> DataProcessorStatus = 0;
    virtual auto updateBodyTracking() -> DataProcessorStatus = 0;
    virtual auto updateBodyTrackingFromFrame(const cv::Mat& frame) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getBodyTracking() const -> BodyTrackingResult = 0;
    virtual auto updateFaceRecognition() -> DataProcessorStatus = 0;
    virtual auto updateFaceRecognitionFromFrame(const cv::Mat& frame) -> DataProcessorStatus = 0;
    [[nodiscard]] virtual auto getFaceRecognition() const -> FaceRecognitionResult = 0;
    virtual void beginRememberingFace() = 0;
    virtual void cancelRememberingFace() = 0;
    [[nodiscard]] virtual auto getPeople() const -> std::vector<std::uint32_t> = 0;
    [[nodiscard]] virtual auto forgetPerson(std::uint32_t personId) -> bool = 0;
    virtual void forgetEveryone() = 0;
    [[nodiscard]] virtual auto savePeople(const std::string& path) const -> bool = 0;
    [[nodiscard]] virtual auto loadPeople(const std::string& path) -> bool = 0;

    virtual void beginEyeTrackingCalibration() = 0;
    [[nodiscard]] virtual auto setEyeTrackingCalibrationTarget(float x, float y) -> bool = 0;
    [[nodiscard]] virtual auto finishEyeTrackingCalibration() -> bool = 0;
    virtual void cancelEyeTrackingCalibration() = 0;
    virtual void clearEyeTrackingCalibration() = 0;
    virtual void setEyeTrackingHeadWeight(float weight) = 0;
    [[nodiscard]] virtual auto correctEyeTrackingDrift(float x, float y) -> bool = 0;
    virtual void resetEyeTrackingDriftCorrection() = 0;
    [[nodiscard]] virtual auto getEyeTrackingCalibrationProgress() const
        -> EyeTrackingCalibrationProgress = 0;
    [[nodiscard]] virtual auto getEyeTrackingCalibrationDiagnostics() const
        -> EyeTrackingCalibrationDiagnostics = 0;
    [[nodiscard]] virtual auto saveEyeTrackingCalibrationProfile(const std::string& path) const
        -> bool = 0;
    [[nodiscard]] virtual auto loadEyeTrackingCalibrationProfile(const std::string& path)
        -> bool = 0;

    [[nodiscard]] virtual auto beginEmotionCalibration() -> bool = 0;
    [[nodiscard]] virtual auto setEmotionCalibrationTarget(const std::string& emotion) -> bool = 0;
    [[nodiscard]] virtual auto finishEmotionCalibration() -> bool = 0;
    virtual void cancelEmotionCalibration() = 0;
    virtual void clearEmotionCalibration() = 0;
    [[nodiscard]] virtual auto getEmotionCalibrationProgress() const
        -> EmotionCalibrationProgress = 0;
    [[nodiscard]] virtual auto getEmotionCalibrationDiagnostics() const
        -> EmotionCalibrationDiagnostics = 0;
    [[nodiscard]] virtual auto saveEmotionCalibrationProfile(const std::string& path) const
        -> bool = 0;
    [[nodiscard]] virtual auto loadEmotionCalibrationProfile(const std::string& path) -> bool = 0;
};

constexpr auto toUFeelStatus(
    DataProcessorStatus status
) noexcept -> UFeelStatus
{
    switch (status)
    {
    case DataProcessorStatus::Ok:
        return UFEEL_STATUS_OK;
    case DataProcessorStatus::InvalidFrame:
    case DataProcessorStatus::FrameUnavailable:
        return UFEEL_STATUS_INVALID_FRAME;
    case DataProcessorStatus::InvalidDetectionType:
    case DataProcessorStatus::InvalidArgument:
        return UFEEL_STATUS_INVALID_ARGUMENT;
    case DataProcessorStatus::UnsupportedFeature:
        return UFEEL_STATUS_UNSUPPORTED_FEATURE;
    case DataProcessorStatus::CameraUnavailable:
        return UFEEL_STATUS_CAMERA_UNAVAILABLE;
    case DataProcessorStatus::InvalidState:
        return UFEEL_STATUS_INVALID_STATE;
    }

    return UFEEL_STATUS_INTERNAL_ERROR;
}

} // namespace ufeel::internal

struct UFeelProcessor
{
    std::unique_ptr<ufeel::internal::ProcessorBackend> processor;
    ufeel::internal::WrapperAllocator* allocator = &ufeel::internal::defaultWrapperAllocator();

    UFeelProcessor(
        const std::string& modelDirectory,
        const std::string& speechModelPath,
        const FrameSource& frameSource = {}
    );
    explicit UFeelProcessor(
        std::unique_ptr<ufeel::internal::ProcessorBackend> backend,
        ufeel::internal::WrapperAllocator& resultAllocator =
            ufeel::internal::defaultWrapperAllocator()
    )
        : processor(std::move(backend))
        , allocator(&resultAllocator)
    {
    }
};

namespace ufeel::internal
{

constexpr auto isNonEmpty(
    const char* text
) noexcept -> bool
{
    return text != nullptr && *text != '\0';
}

template <DetectionType Feature, typename Operation>
auto guardedFeature(
    const char* name, UFeelProcessor* processor, bool validArguments, Operation&& operation
) noexcept -> int32_t
{
    return guarded(
        name,
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, validArguments, &operation] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            if (!validArguments)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }
            if (!processor->processor->isSupported(Feature))
            {
                return UFEEL_STATUS_UNSUPPORTED_FEATURE;
            }
            return std::forward<Operation>(operation)(*processor->processor);
        }
    );
}

template <DetectionType Feature, typename Operation>
auto guardedFeature(
    const char* name, UFeelProcessor* processor, Operation&& operation
) noexcept -> int32_t
{
    return guardedFeature<Feature>(name, processor, true, std::forward<Operation>(operation));
}

} // namespace ufeel::internal

#endif // INTERNAL_UFEELPROCESSOR_HPP
