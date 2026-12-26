#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Calibration/EyeTrackingCalibrationResult.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Text/Text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <optional>
#include <raylib.h>
#include <string>
#include <string_view>

namespace
{

constexpr std::array<float, 5> headWeights{0.0F, 0.25F, 0.5F, 0.75F, 1.0F};
constexpr std::array<std::string_view, headWeights.size()> headWeightLabels{
    "0",
    "0.25",
    "0.5",
    "0.75",
    "1",
};

auto directionsText(
    const ufeel::EyeTrackingResult& eyeTracking
) -> std::string
{
    if (!eyeTracking.isTracked())
    {
        return ufeel::text::directions(eyeTracking);
    }
    return ufeel::text::directions(eyeTracking) + "\n" + ufeel::text::eyes(eyeTracking);
}

} // namespace

auto Harness::drawEyeTrackingTab(
    Vector2 position, float width, bool interactive
) -> float
{
    const std::array<ui::Item, 4> results{
        ui::Heading{.text = "Eye tracking", .action = std::nullopt},
        ui::Paragraph{.text = directionsText(snapshot_->eyeTracking)},
        ui::Paragraph{.text = ufeel::text::eyeTracking(snapshot_->eyeTracking)},
        ui::Paragraph{
            .text = "Position is relative to this window. Maximize before calibrating for a "
                    "larger area.",
            .color = ui::color::mutedText,
        },
    };

    const bool running = eyeTrackingCalibration_->isRunning();
    const std::array<ui::Item, 4> calibration{
        ui::Heading{.text = "Calibration", .action = std::nullopt},
        ui::Buttons{{
            ui::Action{
                .label = running ? "Cancel calibration" : "Calibrate eye tracking",
                .enabled = interactive && !emotionCalibration_->isRunning(),
                .onClick = [this]() -> void { toggleEyeTrackingCalibration(); },
            },
            ui::Action{
                .label = "Reset drift",
                .enabled = interactive && !pendingDriftReset_.valid(),
                .onClick = [this]() -> void {
                    pendingDriftReset_ = session_->execute([](ufeel::Processor& processor) -> void {
                        processor.resetEyeTrackingDriftCorrection();
                    });
                },
            },
        }},
        ui::Paragraph{
            .text = "Correct the drift by pressing D while looking at the pointer.",
            .color = ui::color::mutedText,
        },
        ui::Paragraph{.text = eyeTrackingDiagnostics_},
    };

    const std::array<ui::Item, 3> head{
        ui::Heading{
            .text = "Head weight: " + std::string(headWeightLabels.at(headWeight_)),
            .action = std::nullopt,
        },
        ui::Choice{
            .labels = {headWeightLabels.begin(), headWeightLabels.end()},
            .selected = headWeight_,
            .enabled = interactive,
            .onSelect = [this](std::size_t index) -> void { setHeadWeight(index); },
        },
        ui::Paragraph{
            .text = "How much head rotation adds to the uncalibrated gaze: 0 = eyes only, 1 = eyes "
                    "and head.",
            .color = ui::color::mutedText,
        },
    };

    float height = ui::panel(position, width, results) + ui::spacing;
    height +=
        ui::panel({.x = position.x, .y = position.y + height}, width, calibration) + ui::spacing;
    return height + ui::panel({.x = position.x, .y = position.y + height}, width, head);
}

void Harness::correctEyeTrackingDrift()
{
    if (pendingDriftCorrection_.valid())
    {
        return;
    }
    const Vector2 pointer = GetMousePosition();
    const float x = std::clamp(pointer.x / static_cast<float>(GetScreenWidth()), 0.0F, 1.0F);
    const float y = std::clamp(pointer.y / static_cast<float>(GetScreenHeight()), 0.0F, 1.0F);
    pendingDriftCorrection_ = session_->execute([x, y](ufeel::Processor& processor) -> bool {
        return processor.correctEyeTrackingDrift(x, y);
    });
}

void Harness::setHeadWeight(
    std::size_t index
)
{
    headWeight_ = index;
    const float weight = headWeights.at(index);
    pendingHeadWeight_ = session_->execute([weight](ufeel::Processor& processor) -> void {
        processor.setEyeTrackingHeadWeight(weight);
    });
}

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
