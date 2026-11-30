#include "TestHarness/Harness.hpp"
#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Calibration/EmotionCalibrationResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Text/Text.hpp"

#include <cmath>
#include <exception>
#include <string>

void Harness::toggleEmotionCalibration()
{
    if (emotionCalibration_->isRunning())
    {
        emotionCalibration_->cancel();
        return;
    }

    emotionDiagnostics_ = "Emotion calibration running.";
    emotionCalibration_->start();
}

void Harness::updateEmotionCalibration()
{
    try
    {
        const auto result = emotionCalibration_->update();
        if (!result)
        {
            return;
        }

        if (result->outcome == ufeel::CalibrationOutcome::Succeeded && result->diagnostics)
        {
            emotionCalibrated_ = true;
            emotionDiagnostics_ =
                "Mean accuracy on the recording: " +
                std::to_string(
                    static_cast<int>(std::lround(result->diagnostics->meanAccuracy * 100.0F))
                ) +
                "%";
        }
        else if (result->outcome == ufeel::CalibrationOutcome::Failed && result->diagnostics)
        {
            emotionDiagnostics_ = ufeel::text::emotionCalibrationFailure(*result->diagnostics);
        }
        else
        {
            emotionDiagnostics_ = emotionCalibrated_ ? "Personal emotion calibration kept."
                                                     : "No emotion calibration yet.";
        }
        idleStatus_ = result->message;
    }
    catch (const std::exception& error)
    {
        idleStatus_ = error.what();
    }
}

void Harness::resetEmotionCalibration()
{
    pendingEmotionReset_ = session_->execute([this](ufeel::Processor& processor) -> bool {
        processor.clearEmotionCalibration();
        return emotionProfiles_.remove();
    });
}
