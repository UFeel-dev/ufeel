#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Pipeline/Session.hpp"
#include "ufeel/Text/Text.hpp"

#include <algorithm>
#include <array>
#include <raylib.h>
#include <string>

namespace
{

constexpr float scrollStep = 40.0F;
constexpr float markerRadius = 12.0F;

auto emotionsText(
    const ufeel::EmotionResult& emotions
) -> std::string
{
    if (!emotions.isValid())
    {
        return ufeel::text::emotions(emotions);
    }
    return "Dominant: " + ufeel::text::dominantEmotion(emotions) + "\n" +
           ufeel::text::emotions(emotions);
}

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

void Harness::drawResults(
    Rectangle bounds, bool interactive
)
{
    const bool hovered = CheckCollisionPointRec(GetMousePosition(), bounds);
    if (hovered && interactive)
    {
        resultsScroll_ -= GetMouseWheelMove() * scrollStep;
    }
    resultsScroll_ =
        std::clamp(resultsScroll_, 0.0F, std::max(0.0F, resultsHeight_ - bounds.height));

    const ui::Clip clip(bounds);
    const float top = bounds.y - resultsScroll_;
    float y = top;
    const auto next = [&y](float height) -> void { y += height + ui::spacing; };

    next(
        ui::textCard(
            "Emotions",
            std::array{
                ui::Paragraph{.text = emotionsText(snapshot_->emotions)},
                ui::Paragraph{
                    .text = emotionCalibrated_
                                ? "Using your emotion calibration."
                                : "Using the general model, calibrate emotions to adapt it to you.",
                    .color = ui::color::mutedText,
                },
            },
            {.x = bounds.x, .y = y},
            bounds.width
        )
    );
    next(
        ui::textCard(
            "Eye tracking",
            std::array{
                ui::Paragraph{.text = directionsText(snapshot_->eyeTracking)},
                ui::Paragraph{.text = ufeel::text::eyeTracking(snapshot_->eyeTracking)},
                ui::Paragraph{
                    .text = "Position is relative to this window. Maximize before eye-tracking "
                            "calibration for a larger area.",
                    .color = ui::color::mutedText,
                },
            },
            {.x = bounds.x, .y = y},
            bounds.width
        )
    );
    next(
        ui::textCard(
            "Eye-tracking calibration",
            std::array{ui::Paragraph{.text = eyeTrackingDiagnostics_}},
            {.x = bounds.x, .y = y},
            bounds.width
        )
    );
    next(
        ui::textCard(
            "Emotion calibration",
            std::array{ui::Paragraph{.text = emotionDiagnostics_}},
            {.x = bounds.x, .y = y},
            bounds.width
        )
    );
    next(drawSpeechCard({.x = bounds.x, .y = y}, bounds.width, interactive));
    y += ui::textCard(
        "Heart rate (BPM)",
        std::array{ui::Paragraph{.text = ufeel::text::heartRate(snapshot_->heartRate)}},
        {.x = bounds.x, .y = y},
        bounds.width
    );
    resultsHeight_ = y - top;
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

void Harness::drawGazeMarker() const
{
    const ufeel::EyeTrackingResult& eyeTracking = snapshot_->eyeTracking;
    if (!eyeTracking.isValid())
    {
        return;
    }

    ui::marker(
        {
            .x = eyeTracking.estimatedX * static_cast<float>(GetScreenWidth()),
            .y = eyeTracking.estimatedY * static_cast<float>(GetScreenHeight()),
        },
        markerRadius,
        ui::color::gazeMarker,
        ui::color::text
    );
}
