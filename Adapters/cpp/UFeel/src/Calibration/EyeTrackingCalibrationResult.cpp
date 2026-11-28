#include "ufeel/Calibration/EyeTrackingCalibrationResult.hpp"

#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"
#include "ufeel/Text/Text.hpp"

#include <optional>
#include <string>
#include <string_view>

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
        return "Eye tracking calibrated";
    }
    if (profileSaved)
    {
        return "Eye tracking calibrated and profile saved";
    }
    return "Eye tracking calibrated, but the profile could not be saved";
}

} // namespace

auto EyeTrackingCalibrationResult::success(
    bool profileSaved, bool hasProfileStore
) -> EyeTrackingCalibrationResult
{
    return {
        .outcome = CalibrationOutcome::Succeeded,
        .profileSaved = profileSaved,
        .diagnostics = std::nullopt,
        .message = std::string(successMessage(profileSaved, hasProfileStore)),
    };
}

auto EyeTrackingCalibrationResult::failure(
    const EyeTrackingCalibrationDiagnostics& diagnostics
) -> EyeTrackingCalibrationResult
{
    return {
        .outcome = CalibrationOutcome::Failed,
        .profileSaved = false,
        .diagnostics = diagnostics,
        .message = text::eyeTrackingCalibrationFailure(diagnostics),
    };
}

auto EyeTrackingCalibrationResult::cancelled() -> EyeTrackingCalibrationResult
{
    return {
        .outcome = CalibrationOutcome::Cancelled,
        .profileSaved = false,
        .diagnostics = std::nullopt,
        .message = "Eye tracking calibration cancelled",
    };
}

} // namespace ufeel
