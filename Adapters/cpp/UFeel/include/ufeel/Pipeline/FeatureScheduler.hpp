#ifndef UFEEL_PIPELINE_FEATURESCHEDULER_HPP
#define UFEEL_PIPELINE_FEATURESCHEDULER_HPP

#include "ufeel/Model/Detection.hpp"
#include "ufeel/Pipeline/Clock.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>

namespace ufeel
{

enum class PerformanceMode : std::uint8_t
{
    Full,
    Light,
};

struct FeatureIntervals
{
    Clock::duration emotions = std::chrono::milliseconds(250);
    Clock::duration eyeTracking = std::chrono::milliseconds(30);
    Clock::duration speechToText = std::chrono::milliseconds(100);
    Clock::duration heartRate = std::chrono::seconds(1);
    Clock::duration handTracking = std::chrono::milliseconds(10);
    Clock::duration bodyTracking = std::chrono::milliseconds(10);
    Clock::duration faceRecognition = std::chrono::milliseconds(500);
};

class FeatureScheduler
{
public:

    explicit FeatureScheduler(FeatureIntervals intervals = {});

    /** Light runs hand tracking, body tracking, eye tracking, emotions and face recognition about
     * half as often. Overrides win over it. */
    void setMode(PerformanceMode mode);
    [[nodiscard]] auto mode() const -> PerformanceMode;

    void setOverride(DetectionType feature, Clock::duration interval);
    void clearOverride(DetectionType feature);

    [[nodiscard]] auto takeDue(Clock::time_point now, DetectionType active) -> DetectionType;

private:

    [[nodiscard]] auto overdue(std::size_t index, Clock::time_point now) const -> double;

    [[nodiscard]] auto modeInterval(std::size_t index) const -> Clock::duration;

    mutable std::mutex mutex_;
    PerformanceMode mode_ = PerformanceMode::Full;
    std::array<Clock::duration, singleDetectionTypes.size()> intervals_;
    std::array<std::optional<Clock::duration>, singleDetectionTypes.size()> overrides_;
    std::array<std::optional<Clock::time_point>, singleDetectionTypes.size()> lastRun_;
};

} // namespace ufeel

#endif // UFEEL_PIPELINE_FEATURESCHEDULER_HPP
