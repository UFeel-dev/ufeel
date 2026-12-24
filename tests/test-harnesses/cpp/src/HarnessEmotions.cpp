#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Calibration/EmotionCalibrationResult.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Text/Text.hpp"

#include <array>
#include <cmath>
#include <exception>
#include <optional>
#include <raylib.h>
#include <string>

namespace
{

auto emotionsText(
    const ufeel::EmotionResult& emotions
) -> std::string
{
    auto text = ufeel::text::emotions(emotions);
    if (emotions.isValid())
    {
        text = "Dominant: " + ufeel::text::dominantEmotion(emotions) + "\n" + text;
    }
    return emotions.affect ? text + "\n" + ufeel::text::affect(emotions) : text;
}

} // namespace

auto Harness::drawEmotionsTab(
    Vector2 position, float width, bool interactive
) -> float
{
    const std::array<ui::Item, 3> results{
        ui::Heading{.text = "Emotions", .action = std::nullopt},
        ui::Paragraph{.text = emotionsText(snapshot_->emotions)},
        ui::Paragraph{
            .text = emotionCalibrated_
                        ? "Using your emotion calibration."
                        : "Using the general model, calibrate emotions to adapt it to you.",
            .color = ui::color::mutedText,
        },
    };

    const bool running = emotionCalibration_->isRunning();
    const std::array<ui::Item, 3> calibration{
        ui::Heading{.text = "Calibration", .action = std::nullopt},
        ui::Buttons{{
            ui::Action{
                .label = running ? "Cancel calibration" : "Calibrate emotions",
                .enabled = interactive && !eyeTrackingCalibration_->isRunning(),
                .onClick = [this]() -> void { toggleEmotionCalibration(); },
            },
            ui::Action{
                .label = "Reset",
                .enabled = interactive && emotionCalibrated_ && !calibrating() &&
                           !pendingEmotionReset_.valid(),
                .onClick = [this]() -> void { resetEmotionCalibration(); },
            },
        }},
        ui::Paragraph{.text = emotionDiagnostics_},
    };

    const float height = ui::panel(position, width, results) + ui::spacing;
    return height + ui::panel({.x = position.x, .y = position.y + height}, width, calibration);
}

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
