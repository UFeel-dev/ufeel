#include "Emotions/Inference/AffectTracker.hpp"

#include "Emotions/EmotionResult.hpp"
#include "Emotions/Inference/EmotionTracker.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <vector>

namespace
{

constexpr float kCalibrationShare = 0.5F;

} // namespace

auto affectFromProbabilities(
    const std::vector<float>& probabilities, const std::vector<Affect>& weights
) -> Affect
{
    if (probabilities.size() != weights.size())
    {
        throw std::invalid_argument("Affect needs one weight per class");
    }

    Affect affect{.source = AffectSource::Emotions};
    for (std::size_t index = 0; index < weights.size(); ++index)
    {
        affect.valence += probabilities.at(index) * weights.at(index).valence;
        affect.arousal += probabilities.at(index) * weights.at(index).arousal;
    }
    return affect;
}

auto withCalibration(
    const Affect& model, const Affect& general, const Affect& calibrated
) -> Affect
{
    return {
        .valence = model.valence + (kCalibrationShare * (calibrated.valence - general.valence)),
        .arousal = model.arousal + (kCalibrationShare * (calibrated.arousal - general.arousal)),
        .source = model.source,
    };
}

AffectTracker::AffectTracker(
    EmotionTrackerSettings settings
)
    : settings_(settings)
{
}

void AffectTracker::reset()
{
    smoothed_.reset();
    secondsWithoutAffect_ = 0.0;
}

auto AffectTracker::update(
    const std::optional<Affect>& affect, std::chrono::duration<double> elapsed
) -> std::optional<Affect>
{
    if (!affect)
    {
        secondsWithoutAffect_ += elapsed.count();
        if (secondsWithoutAffect_ >= settings_.faceTimeoutSeconds)
        {
            reset();
        }
        return std::nullopt;
    }

    secondsWithoutAffect_ = 0.0;
    const Affect target{
        .valence = std::clamp(affect->valence, -1.0F, 1.0F),
        .arousal = std::clamp(affect->arousal, -1.0F, 1.0F),
        .source = affect->source,
    };
    if (!smoothed_)
    {
        smoothed_ = target;
        return smoothed_;
    }

    const auto weight = static_cast<float>(settings_.smoothingWeight(elapsed));
    smoothed_->valence += weight * (target.valence - smoothed_->valence);
    smoothed_->arousal += weight * (target.arousal - smoothed_->arousal);
    smoothed_->source = target.source;
    return smoothed_;
}
