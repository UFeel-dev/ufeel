#ifndef UFEEL_CALIBRATION_EYETRACKINGCALIBRATIONRESULT_HPP
#define UFEEL_CALIBRATION_EYETRACKINGCALIBRATIONRESULT_HPP

#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"

#include <optional>
#include <string>

namespace ufeel
{

struct EyeTrackingCalibrationResult
{
    CalibrationOutcome outcome = CalibrationOutcome::Cancelled;
    bool profileSaved = false;
    std::optional<EyeTrackingCalibrationDiagnostics> diagnostics;
    std::string message;

    [[nodiscard]] static auto success(bool profileSaved, bool hasProfileStore)
        -> EyeTrackingCalibrationResult;
    [[nodiscard]] static auto failure(const EyeTrackingCalibrationDiagnostics& diagnostics)
        -> EyeTrackingCalibrationResult;
    [[nodiscard]] static auto cancelled() -> EyeTrackingCalibrationResult;
};

} // namespace ufeel

#endif // UFEEL_CALIBRATION_EYETRACKINGCALIBRATIONRESULT_HPP
