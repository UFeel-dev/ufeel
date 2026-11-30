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
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Pipeline/Session.hpp"
#include "ufeel/Pipeline/Snapshot.hpp"

#include <atomic>
#include <chrono>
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

    explicit Harness(std::filesystem::path packageDirectory);
    ~Harness() = default;

    Harness(const Harness&) = delete;
    Harness(Harness&&) = delete;
    auto operator=(const Harness&) -> Harness& = delete;
    auto operator=(Harness&&) -> Harness& = delete;

    void run();

private:

    void startSession(ufeel::SpeechLanguage language);
    static void showLoading(ufeel::SpeechLanguage language);

    void update();
    void draw();

    [[nodiscard]] auto status() const -> std::string_view;
    [[nodiscard]] auto calibrating() const -> bool;
    void drawCamera(Rectangle bounds) const;
    void drawResults(Rectangle bounds, bool interactive);
    void drawBottomBar(Rectangle bounds, float statusWidth, bool interactive);
    void drawGazeMarker() const;
    void correctEyeTrackingDrift();

    void toggleEyeTrackingCalibration();
    void updateEyeTrackingCalibration();

    void toggleEmotionCalibration();
    void updateEmotionCalibration();
    void resetEmotionCalibration();

    [[nodiscard]] static auto languageName(ufeel::SpeechLanguage language) -> std::string_view;
    void switchLanguage(ufeel::SpeechLanguage language);
    void refreshMicrophones();
    auto drawSpeechCard(Vector2 position, float width, bool interactive) -> float;

    template <typename Result, typename Handler>
    void poll(std::future<Result>& pending, Handler handle);

    ui::Window window_;
    std::filesystem::path packageDirectory_;
    ufeel::EyeTrackingCalibrationProfileStore eyeTrackingProfiles_;
    ufeel::EmotionCalibrationProfileStore emotionProfiles_;
    std::string idleStatus_;
    CameraFeed camera_;
    std::atomic<bool> microphonesChanged_ = false;
    ufeel::SpeechLanguage language_ = ufeel::SpeechLanguage::French;
    std::optional<ufeel::SpeechLanguage> requestedLanguage_;
    std::unique_ptr<ufeel::Session> session_;
    EyeTrackingCalibrationOverlay eyeTrackingOverlay_;
    EmotionCalibrationOverlay emotionOverlay_;
    std::unique_ptr<ufeel::EyeTrackingCalibration> eyeTrackingCalibration_;
    std::unique_ptr<ufeel::EmotionCalibration> emotionCalibration_;

    std::shared_ptr<const ufeel::Snapshot> snapshot_;
    std::future<void> pendingSpeech_;
    std::future<std::vector<ufeel::Microphone>> pendingMicrophones_;
    std::future<bool> pendingSelection_;
    std::future<bool> pendingEmotionReset_;
    std::future<bool> pendingDriftCorrection_;
    std::string selectingName_;
    std::vector<ufeel::Microphone> microphones_;
    std::string eyeTrackingDiagnostics_ = "No eye-tracking calibration yet.";
    std::string emotionDiagnostics_ = "No emotion calibration yet.";
    bool emotionCalibrated_ = false;
    float resultsScroll_ = 0.0F;
    float resultsHeight_ = 0.0F;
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
