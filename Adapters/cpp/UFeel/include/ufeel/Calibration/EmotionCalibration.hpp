#ifndef UFEEL_CALIBRATION_EMOTIONCALIBRATION_HPP
#define UFEEL_CALIBRATION_EMOTIONCALIBRATION_HPP

#include "ufeel/Calibration/EmotionCalibrationPresenter.hpp"
#include "ufeel/Calibration/EmotionCalibrationResult.hpp"
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Pipeline/Clock.hpp"
#include "ufeel/Pipeline/Session.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <future>
#include <optional>

namespace ufeel
{

struct EmotionCalibrationTiming
{
    Clock::duration steadyFace = std::chrono::seconds(2);
    Clock::duration readinessPoll = std::chrono::milliseconds(100);
    Clock::duration perEmotion = std::chrono::seconds(8);
    Clock::duration maxPerEmotion = std::chrono::seconds(12);
    Clock::duration progressPoll = std::chrono::milliseconds(200);
};

class EmotionCalibration
{
public:

    static constexpr std::array<Emotion, 7> emotions{
        Emotion::Neutral,
        Emotion::Happy,
        Emotion::Sad,
        Emotion::Angry,
        Emotion::Surprised,
        Emotion::Fearful,
        Emotion::Disgusted,
    };

    EmotionCalibration(
        Session& session,
        EmotionCalibrationPresenter& presenter,
        const EmotionCalibrationProfileStore* profiles = nullptr,
        EmotionCalibrationTiming timing = {}
    );
    ~EmotionCalibration();

    EmotionCalibration(const EmotionCalibration&) = delete;
    auto operator=(const EmotionCalibration&) -> EmotionCalibration& = delete;
    EmotionCalibration(EmotionCalibration&&) = delete;
    auto operator=(EmotionCalibration&&) -> EmotionCalibration& = delete;

    void start();
    void cancel();

    [[nodiscard]] auto isRunning() const -> bool;

    auto update() -> std::optional<EmotionCalibrationResult>;

private:

    enum class Phase : std::uint8_t
    {
        Idle,
        Beginning,
        WaitingForFace,
        SettingTarget,
        CollectingTarget,
        Finishing,
    };

    [[nodiscard]] auto advance(Clock::time_point now) -> std::optional<EmotionCalibrationResult>;
    void waitForSteadyFace(Clock::time_point now);
    void beginTarget(std::size_t index);
    void collectTarget(Clock::time_point now);

    void releaseSession();
    void stop();

    Session& session_;
    EmotionCalibrationPresenter& presenter_;
    const EmotionCalibrationProfileStore* profiles_;
    EmotionCalibrationTiming timing_;

    Phase phase_ = Phase::Idle;
    bool cancelRequested_ = false;
    bool nativeStarted_ = false;
    std::size_t targetIndex_ = 0;
    std::optional<Clock::time_point> steadySince_;
    Clock::time_point nextPoll_;
    Clock::time_point targetStart_;

    std::future<std::optional<EmotionCalibrationResult>> pendingBegin_;
    std::future<void> pendingCommand_;
    std::future<EmotionCalibrationProgress> pendingProgress_;
    std::future<EmotionCalibrationResult> pendingResult_;
};

} // namespace ufeel

#endif // UFEEL_CALIBRATION_EMOTIONCALIBRATION_HPP
