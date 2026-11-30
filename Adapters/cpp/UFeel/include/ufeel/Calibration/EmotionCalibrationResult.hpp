#ifndef UFEEL_CALIBRATION_EMOTIONCALIBRATIONRESULT_HPP
#define UFEEL_CALIBRATION_EMOTIONCALIBRATIONRESULT_HPP

#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"

#include <optional>
#include <string>

namespace ufeel
{

struct EmotionCalibrationResult
{
    CalibrationOutcome outcome = CalibrationOutcome::Cancelled;
    bool profileSaved = false;
    std::optional<EmotionCalibrationDiagnostics> diagnostics;
    std::optional<Emotion> hardestEmotion;
    std::string message;

    [[nodiscard]] static auto success(
        bool profileSaved,
        bool hasProfileStore,
        const EmotionCalibrationDiagnostics& diagnostics,
        std::optional<Emotion> hardestEmotion
    ) -> EmotionCalibrationResult;
    [[nodiscard]] static auto failure(const EmotionCalibrationDiagnostics& diagnostics)
        -> EmotionCalibrationResult;
    [[nodiscard]] static auto cancelled() -> EmotionCalibrationResult;
};

} // namespace ufeel

#endif // UFEEL_CALIBRATION_EMOTIONCALIBRATIONRESULT_HPP
