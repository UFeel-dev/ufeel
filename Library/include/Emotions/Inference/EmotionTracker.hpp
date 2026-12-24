#ifndef EMOTIONS_INFERENCE_EMOTIONTRACKER_HPP
#define EMOTIONS_INFERENCE_EMOTIONTRACKER_HPP

#include <chrono>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct EmotionTrackerSettings
{
    double smoothingSeconds = 0.25;
    double releaseRatio = 0.8;
    double faceTimeoutSeconds = 1.0;

    [[nodiscard]] auto smoothingWeight(std::chrono::duration<double> elapsed) const -> double;
};

class EmotionTracker
{
public:

    EmotionTracker(
        std::vector<std::string> classes,
        const std::vector<float>& thresholds,
        EmotionTrackerSettings settings
    );

    [[nodiscard]] auto update(
        const std::optional<std::vector<float>>& probabilities,
        std::chrono::duration<double> elapsed
    ) -> std::map<std::string, float>;

    void reset();

private:

    std::vector<std::string> classes_;
    std::vector<double> activateAt_;
    std::vector<double> releaseBelow_;
    EmotionTrackerSettings settings_;
    std::vector<double> scores_;
    std::vector<bool> active_;
    double secondsWithoutFace_ = 0.0;
};

#endif // EMOTIONS_INFERENCE_EMOTIONTRACKER_HPP
