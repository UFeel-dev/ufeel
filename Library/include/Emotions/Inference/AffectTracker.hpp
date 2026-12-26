#ifndef EMOTIONS_INFERENCE_AFFECTTRACKER_HPP
#define EMOTIONS_INFERENCE_AFFECTTRACKER_HPP

#include "Emotions/EmotionResult.hpp"
#include "Emotions/Inference/EmotionTracker.hpp"

#include <chrono>
#include <optional>
#include <vector>

[[nodiscard]] auto
affectFromProbabilities(const std::vector<float>& probabilities, const std::vector<Affect>& weights)
    -> Affect;

[[nodiscard]] auto
withCalibration(const Affect& model, const Affect& general, const Affect& calibrated) -> Affect;

class AffectTracker
{
public:

    explicit AffectTracker(EmotionTrackerSettings settings);

    [[nodiscard]] auto
    update(const std::optional<Affect>& affect, std::chrono::duration<double> elapsed)
        -> std::optional<Affect>;

    void reset();

private:

    EmotionTrackerSettings settings_;
    std::optional<Affect> smoothed_;
    double secondsWithoutAffect_ = 0.0;
};

#endif // EMOTIONS_INFERENCE_AFFECTTRACKER_HPP
