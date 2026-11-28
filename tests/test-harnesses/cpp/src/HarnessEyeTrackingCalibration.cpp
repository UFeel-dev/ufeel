#include "TestHarness/Harness.hpp"
#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Calibration/EyeTrackingCalibrationResult.hpp"

#include <exception>

void Harness::toggleEyeTrackingCalibration()
{
    if (eyeTrackingCalibration_->isRunning())
    {
        eyeTrackingCalibration_->cancel();
        return;
    }

    eyeTrackingDiagnostics_ = "No eye-tracking calibration yet.";
    eyeTrackingCalibration_->start();
}

void Harness::updateEyeTrackingCalibration()
{
    try
    {
        const auto result = eyeTrackingCalibration_->update();
        if (!result)
        {
            return;
        }

        if (result->outcome == ufeel::CalibrationOutcome::Succeeded)
        {
            eyeTrackingDiagnostics_ = "Eye-tracking calibration completed successfully.";
        }
        else if (result->diagnostics)
        {
            eyeTrackingDiagnostics_ = result->message;
        }
        idleStatus_ = result->message;
    }
    catch (const std::exception& error)
    {
        idleStatus_ = error.what();
    }
}
