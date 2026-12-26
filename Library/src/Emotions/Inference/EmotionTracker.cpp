#include "Emotions/Inference/EmotionTracker.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

auto EmotionTrackerSettings::smoothingWeight(
    std::chrono::duration<double> elapsed
) const -> double
{
    return smoothingSeconds > 0.0 ? 1.0 - std::exp(-elapsed.count() / smoothingSeconds) : 1.0;
}

EmotionTracker::EmotionTracker(
    std::vector<std::string> classes,
    const std::vector<float>& thresholds,
    EmotionTrackerSettings settings
)
    : classes_(std::move(classes))
    , settings_(settings)
{
    if (classes_.empty() || thresholds.size() != classes_.size())
    {
        throw std::invalid_argument("Emotion tracker needs one threshold per class");
    }
    for (const float threshold : thresholds)
    {
        activateAt_.push_back(threshold);
        releaseBelow_.push_back(threshold * settings_.releaseRatio);
    }
    reset();
}

void EmotionTracker::reset()
{
    scores_.clear();
    active_.assign(classes_.size(), false);
    secondsWithoutFace_ = 0.0;
}

auto EmotionTracker::update(
    const std::optional<std::vector<float>>& probabilities, std::chrono::duration<double> elapsed
) -> std::map<std::string, float>
{
    if (!probabilities)
    {
        secondsWithoutFace_ += elapsed.count();
        if (secondsWithoutFace_ >= settings_.faceTimeoutSeconds)
        {
            reset();
        }
        return {};
    }
    if (probabilities->size() != classes_.size())
    {
        throw std::invalid_argument("Emotion probabilities do not match the model classes");
    }

    secondsWithoutFace_ = 0.0;
    if (scores_.empty())
    {
        scores_.assign(probabilities->begin(), probabilities->end());
    }
    else
    {
        const double alpha = settings_.smoothingWeight(elapsed);
        for (std::size_t index = 0; index < scores_.size(); ++index)
        {
            scores_.at(index) += alpha * (probabilities->at(index) - scores_.at(index));
        }
    }

    std::map<std::string, float> active;
    for (std::size_t index = 0; index < scores_.size(); ++index)
    {
        const double limit = active_.at(index) ? releaseBelow_.at(index) : activateAt_.at(index);
        active_.at(index) = scores_.at(index) >= limit;
        if (active_.at(index))
        {
            active.emplace(classes_.at(index), static_cast<float>(scores_.at(index)));
        }
    }
    return active;
}
