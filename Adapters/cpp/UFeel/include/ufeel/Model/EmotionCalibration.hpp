#ifndef UFEEL_MODEL_EMOTIONCALIBRATION_HPP
#define UFEEL_MODEL_EMOTIONCALIBRATION_HPP

#include <cstdint>
#include <optional>

namespace ufeel
{

enum class EmotionCalibrationFailureReason : std::uint8_t
{
    None,
    NotCalibrating,
    UnsupportedModel,
    MissingEmotions,
    InsufficientSamples,
    SolveFailed,
    IndistinctExpressions,
};

struct EmotionCalibrationProgress
{
    int targetsWithEnoughSamples = 0;
    int targetCount = 0;
    int samplesForCurrentTarget = 0;
    int requiredSamplesPerTarget = 0;

    [[nodiscard]] auto currentTargetComplete() const -> bool
    {
        return samplesForCurrentTarget >= requiredSamplesPerTarget;
    }
};

struct EmotionCalibrationDiagnostics
{
    EmotionCalibrationFailureReason failureReason = EmotionCalibrationFailureReason::None;
    int targetCount = 0;
    int targetsWithEnoughSamples = 0;
    int minimumSamples = 0;
    int maximumSamples = 0;
    float meanAccuracy = 0.0F;
    std::optional<int> weakestTarget;
    float weakestTargetAccuracy = 0.0F;
};

} // namespace ufeel

#endif // UFEEL_MODEL_EMOTIONCALIBRATION_HPP
