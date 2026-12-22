#ifndef UFEEL_NATIVE_PROCESSOR_HPP
#define UFEEL_NATIVE_PROCESSOR_HPP

#include "ufeel.h"
#include "ufeel/Configuration/PackageLayout.hpp"
#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Model/Camera.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Model/Frame.hpp"
#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"
#include "ufeel/Model/Status.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ufeel
{

class Processor
{
public:

    explicit Processor(const PackageLayout& layout, const FrameSource& frameSource = {});
    Processor(
        const std::filesystem::path& modelDirectory,
        const std::filesystem::path& speechModelPath,
        const FrameSource& frameSource = {}
    );

    [[nodiscard]] static auto
    adopt(UFeelProcessor* handle, FrameSourceKind frameSource = FrameSourceKind::Camera)
        -> Processor;

    [[nodiscard]] auto frameSource() const -> FrameSourceKind;
    [[nodiscard]] auto supportedFeatures() -> DetectionType;

    [[nodiscard]] auto update(DetectionType features) -> Status;
    [[nodiscard]] auto updateFromFrame(DetectionType features, const Frame& frame) -> Status;
    [[nodiscard]] auto updateFromCurrentFrame(DetectionType features) -> Status;
    [[nodiscard]] auto updateFrame() -> Status;
    [[nodiscard]] auto setFrame(const Frame& frame) -> Status;

    [[nodiscard]] auto frameSize() -> std::optional<FrameSize>;
    [[nodiscard]] auto copyFrame(Frame& destination) -> bool;
    [[nodiscard]] auto
    copyFrameBgra(std::span<std::uint8_t> destination, int rowBytes, FrameSize size) -> bool;

    [[nodiscard]] auto emotions() -> EmotionResult;
    [[nodiscard]] auto eyeTracking() -> EyeTrackingResult;
    [[nodiscard]] auto speechToText() -> SpeechToTextResult;
    [[nodiscard]] auto heartRate() -> HeartRateResult;
    [[nodiscard]] auto handTracking() -> HandTrackingResult;
    [[nodiscard]] auto bodyTracking() -> BodyTrackingResult;
    [[nodiscard]] auto faceRecognition() -> FaceRecognitionResult;

    /** Records the closest face over the next updates, until the result is valid with the id of the
     * person. Ask the person first, this is biometric data. */
    void beginRememberingFace();
    void cancelRememberingFace();
    /** Empty without face-recognition support. */
    [[nodiscard]] auto people() -> std::vector<std::uint32_t>;
    /** False for an unknown person. The people file is unchanged until savePeople(). */
    [[nodiscard]] auto forgetPerson(std::uint32_t personId) -> bool;
    /** The people file is unchanged until savePeople(). */
    void forgetEveryone();
    [[nodiscard]] auto savePeople(const std::filesystem::path& path) -> bool;
    /** False when the file is missing, invalid or from another recognition model. */
    [[nodiscard]] auto loadPeople(const std::filesystem::path& path) -> bool;

    void setSpeechToTextEnabled(bool enabled);
    /** Empty restores free dictation. False when no phrase uses a word of the speech model. */
    [[nodiscard]] auto setSpeechVocabulary(const std::vector<std::string>& phrases) -> bool;
    void setSpeechClearDelay(std::chrono::milliseconds delay);
    /** Loads in the calling thread and clears the vocabulary. False, keeping the current model,
     * when it cannot be loaded. */
    [[nodiscard]] auto setSpeechModel(const std::filesystem::path& modelPath) -> bool;
    /** Empty accepts every watch packet. */
    void setHeartRatePairingCode(const std::string& code);
    void setEyeTrackingHeadWeight(float weight);
    /** count is 1 or 2. */
    void setHandTrackingMaxHands(int count);
    /** The part of the mirrored camera view that covers the whole screen for the hand pointer. */
    void setHandTrackingPointerArea(const FaceBox& area);
    [[nodiscard]] auto correctEyeTrackingDrift(float screenX, float screenY) -> bool;
    void resetEyeTrackingDriftCorrection();

    [[nodiscard]] auto cameras() -> std::vector<Camera>;
    /** An empty id selects the camera of the frame source. False when no listed camera has this id.
     */
    [[nodiscard]] auto selectCamera(const CameraSelection& selection) -> bool;

    [[nodiscard]] auto microphones() -> std::vector<Microphone>;
    [[nodiscard]] auto selectMicrophone(const std::string& id) -> bool;
    [[nodiscard]] auto haveMicrophonesChanged() -> bool;

    void beginEyeTrackingCalibration();
    void setEyeTrackingCalibrationTarget(float screenX, float screenY);
    [[nodiscard]] auto finishEyeTrackingCalibration() -> bool;
    void cancelEyeTrackingCalibration();
    /** Removes the active calibration, so there is no screen position until the next one. */
    void clearEyeTrackingCalibration();
    [[nodiscard]] auto eyeTrackingCalibrationProgress() -> EyeTrackingCalibrationProgress;
    [[nodiscard]] auto eyeTrackingCalibrationDiagnostics() -> EyeTrackingCalibrationDiagnostics;
    [[nodiscard]] auto saveEyeTrackingCalibrationProfile(const std::filesystem::path& path) -> bool;
    [[nodiscard]] auto loadEyeTrackingCalibrationProfile(const std::filesystem::path& path) -> bool;

    [[nodiscard]] auto beginEmotionCalibration() -> bool;
    void setEmotionCalibrationTarget(Emotion emotion);
    [[nodiscard]] auto finishEmotionCalibration() -> bool;
    void cancelEmotionCalibration();
    void clearEmotionCalibration();
    [[nodiscard]] auto emotionCalibrationProgress() -> EmotionCalibrationProgress;
    [[nodiscard]] auto emotionCalibrationDiagnostics() -> EmotionCalibrationDiagnostics;
    [[nodiscard]] auto saveEmotionCalibrationProfile(const std::filesystem::path& path) -> bool;
    [[nodiscard]] auto loadEmotionCalibrationProfile(const std::filesystem::path& path) -> bool;

private:

    struct Destroy
    {
        void operator()(UFeelProcessor* handle) const noexcept;
    };

    Processor(UFeelProcessor* handle, FrameSourceKind frameSource);

    [[nodiscard]] auto handle() const -> UFeelProcessor*;

    std::unique_ptr<UFeelProcessor, Destroy> handle_;
    FrameSourceKind frameSource_;
};

} // namespace ufeel

#endif // UFEEL_NATIVE_PROCESSOR_HPP
