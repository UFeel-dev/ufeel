#ifndef TESTHARNESS_HARNESS_HPP
#define TESTHARNESS_HARNESS_HPP

#include "TestHarness/CameraFeed.hpp"
#include "TestHarness/EmotionCalibrationOverlay.hpp"
#include "TestHarness/EyeTrackingCalibrationOverlay.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Calibration/EmotionCalibration.hpp"
#include "ufeel/Calibration/EyeTrackingCalibration.hpp"
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp"
#include "ufeel/Configuration/PackageLayout.hpp"
#include "ufeel/Model/Camera.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Pipeline/Session.hpp"
#include "ufeel/Pipeline/Snapshot.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <future>
#include <memory>
#include <optional>
#include <raylib.h>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

class Harness final
{
public:

    Harness(const std::filesystem::path& packageDirectory, std::filesystem::path videoPath);
    ~Harness() = default;

    Harness(const Harness&) = delete;
    Harness(Harness&&) = delete;
    auto operator=(const Harness&) -> Harness& = delete;
    auto operator=(Harness&&) -> Harness& = delete;

    void run();

private:

    void startSession();
    static void showLoading();

    void update();
    void handleKeys();
    void pollPending();
    void selectTab(std::size_t tab);

    void draw();
    [[nodiscard]] auto status() const -> std::string_view;
    [[nodiscard]] auto calibrating() const -> bool;
    [[nodiscard]] auto libraryText() const -> std::string;
    [[nodiscard]] auto timingsText() const -> std::string;
    void drawCamera(Rectangle bounds) const;
    void drawPanel(Rectangle bounds, bool interactive);
    void drawBottomBar(Rectangle bounds) const;
    void drawGazeMarker() const;

    auto drawDevicesTab(Vector2 position, float width, bool interactive) -> float;
    [[nodiscard]] auto cameraSource() const -> std::string;
    [[nodiscard]] auto currentCamera() const -> std::optional<std::size_t>;
    void refreshCameras();
    void selectCamera(const std::string& id, const std::string& name);
    void refreshMicrophones();
    void switchLanguage(ufeel::SpeechLanguage language);

    auto drawEmotionsTab(Vector2 position, float width, bool interactive) -> float;
    void toggleEmotionCalibration();
    void updateEmotionCalibration();
    void resetEmotionCalibration();

    auto drawEyeTrackingTab(Vector2 position, float width, bool interactive) -> float;
    void toggleEyeTrackingCalibration();
    void updateEyeTrackingCalibration();
    void correctEyeTrackingDrift();
    void setHeadWeight(std::size_t index);

    auto drawSpeechTab(Vector2 position, float width, bool interactive) -> float;
    void applyVocabulary();

    auto drawHeartRateTab(Vector2 position, float width, bool interactive) -> float;
    void applyPairingCode();

    auto drawHandTrackingTab(Vector2 position, float width, bool interactive) -> float;
    void setMaxHands(std::size_t count);
    void drawHands(Rectangle frame) const;
    void drawHandPointer() const;
    [[nodiscard]] auto drawBodyTrackingTab(Vector2 position, float width) const -> float;
    void drawBody(Rectangle frame) const;
    auto drawFaceRecognitionTab(Vector2 position, float width, bool interactive) -> float;
    void toggleFaceRecognition();

    template <typename Result, typename Handler>
    void poll(std::future<Result>& pending, Handler handle);

    ui::Window window_;
    ufeel::PackageLayout layout_;
    std::filesystem::path videoPath_;
    ufeel::EyeTrackingCalibrationProfileStore eyeTrackingProfiles_;
    ufeel::EmotionCalibrationProfileStore emotionProfiles_;
    std::string idleStatus_;
    CameraFeed camera_;
    std::atomic<bool> microphonesChanged_ = false;
    std::unique_ptr<ufeel::Session> session_;
    EyeTrackingCalibrationOverlay eyeTrackingOverlay_;
    EmotionCalibrationOverlay emotionOverlay_;
    std::unique_ptr<ufeel::EyeTrackingCalibration> eyeTrackingCalibration_;
    std::unique_ptr<ufeel::EmotionCalibration> emotionCalibration_;
    std::shared_ptr<const ufeel::Snapshot> snapshot_;

    std::size_t tab_ = 0;
    float panelScroll_ = 0.0F;
    float panelHeight_ = 0.0F;

    std::vector<ufeel::Camera> cameras_;
    std::string selectedCameraId_;
    std::string selectingCameraId_;
    std::string selectingCameraName_;
    bool highResolution_ = false;
    std::future<std::vector<ufeel::Camera>> pendingCameras_;
    std::future<bool> pendingCameraSelection_;

    std::vector<ufeel::Microphone> microphones_;
    std::string selectingMicrophoneName_;
    std::future<std::vector<ufeel::Microphone>> pendingMicrophones_;
    std::future<bool> pendingMicrophoneSelection_;

    std::vector<ufeel::SpeechLanguage> languages_;
    ufeel::SpeechLanguage language_ = ufeel::SpeechLanguage::French;
    ufeel::SpeechLanguage requestedLanguage_ = ufeel::SpeechLanguage::French;
    std::future<bool> pendingLanguage_;

    std::future<void> pendingSpeech_;
    ui::TextInput vocabulary_;
    std::size_t requestedPhrases_ = 0;
    std::string vocabularyStatus_ = "Free dictation";
    std::future<std::vector<std::string>> pendingVocabulary_;

    ui::TextInput pairingCode_{.text = {}, .maxBytes = 16};
    std::string requestedPairingCode_;
    std::string pairingStatus_ = "Every watch is accepted";
    std::future<void> pendingPairingCode_;

    std::size_t maxHands_ = 2;
    std::future<void> pendingMaxHands_;

    bool recognizing_ = false;
    std::future<void> pendingPeople_;

    std::size_t headWeight_ = 0;
    std::future<void> pendingHeadWeight_;
    std::future<void> pendingDriftReset_;
    std::future<bool> pendingDriftCorrection_;

    std::future<bool> pendingEmotionReset_;
    std::string eyeTrackingDiagnostics_ = "No eye-tracking calibration yet.";
    std::string emotionDiagnostics_ = "No emotion calibration yet.";
    bool emotionCalibrated_ = false;
};

template <typename Result, typename Handler>
void Harness::poll(
    std::future<Result>& pending, Handler handle
)
{
    if (!pending.valid() || pending.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
    {
        return;
    }

    try
    {
        if constexpr (std::is_void_v<Result>)
        {
            pending.get();
            handle();
        }
        else
        {
            handle(pending.get());
        }
    }
    catch (const std::exception& error)
    {
        idleStatus_ = error.what();
    }
}

#endif // TESTHARNESS_HARNESS_HPP
