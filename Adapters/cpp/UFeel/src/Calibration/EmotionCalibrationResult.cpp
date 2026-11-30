#include "ufeel/Calibration/EmotionCalibrationResult.hpp"

#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Text/Text.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace ufeel
{

namespace
{

auto successMessage(
    bool profileSaved, bool hasProfileStore
) -> std::string_view
{
    if (!hasProfileStore)
    {
        return "Emotions calibrated";
    }
    if (profileSaved)
    {
        return "Emotions calibrated and profile saved";
    }
    return "Emotions calibrated, but the profile could not be saved";
}

} // namespace

auto EmotionCalibrationResult::success(
    bool profileSaved,
    bool hasProfileStore,
    const EmotionCalibrationDiagnostics& diagnostics,
    std::optional<Emotion> hardestEmotion
) -> EmotionCalibrationResult
{
    std::string message(successMessage(profileSaved, hasProfileStore));
    if (hardestEmotion)
    {
        message += ". " + text::emotionCalibrationHint(*hardestEmotion);
    }
    return {
        .outcome = CalibrationOutcome::Succeeded,
        .profileSaved = profileSaved,
        .diagnostics = diagnostics,
        .hardestEmotion = hardestEmotion,
        .message = std::move(message),
    };
}

auto EmotionCalibrationResult::failure(
    const EmotionCalibrationDiagnostics& diagnostics
) -> EmotionCalibrationResult
{
    return {
        .outcome = CalibrationOutcome::Failed,
        .profileSaved = false,
        .diagnostics = diagnostics,
        .hardestEmotion = std::nullopt,
        .message = text::emotionCalibrationFailure(diagnostics),
    };
}

auto EmotionCalibrationResult::cancelled() -> EmotionCalibrationResult
{
    return {
        .outcome = CalibrationOutcome::Cancelled,
        .profileSaved = false,
        .diagnostics = std::nullopt,
        .hardestEmotion = std::nullopt,
        .message = "Emotion calibration cancelled",
    };
}

} // namespace ufeel
