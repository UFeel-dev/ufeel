#include "TestHarness/Harness.hpp"

#include "TestHarness/Ui.hpp"
#include "ufeel/Calibration/EmotionCalibration.hpp"
#include "ufeel/Calibration/EyeTrackingCalibration.hpp"
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp"
#include "ufeel/Configuration/PackageLayout.hpp"
#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Pipeline/Session.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <raylib.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr int initialWidth = 1280;
constexpr int initialHeight = 850;
constexpr float resultsWidth = 380.0F;
constexpr float buttonHeight = 40.0F;
constexpr float buttonPadding = 32.0F;
constexpr float minimumBarHeight = 72.0F;
constexpr float loadingSize = 30.0F;

constexpr std::string_view enableSpeechLabel = "Enable speech";
constexpr std::string_view disableSpeechLabel = "Disable speech";
constexpr std::string_view resetEmotionsLabel = "Reset emotions";
constexpr std::string_view calibrateEmotionsLabel = "Calibrate emotions";
constexpr std::string_view calibrateEyeTrackingLabel = "Calibrate eye tracking";
constexpr std::string_view cancelCalibrationLabel = "Cancel calibration";

struct ProfileLoad
{
    bool loaded = false;
    std::optional<std::string> message;
};

template <typename Store>
auto loadProfile(
    const Store& profiles, ufeel::Processor& processor, std::string_view kind
) -> ProfileLoad
{
    try
    {
        switch (profiles.load(processor))
        {
        case ufeel::ProfileLoadResult::Loaded:
            return {
                .loaded = true, .message = "Loaded saved " + std::string(kind) + " calibration"};
        case ufeel::ProfileLoadResult::Invalid:
            return {
                .loaded = false,
                .message = "Saved " + std::string(kind) +
                           " calibration is invalid, recalibrate to replace it",
            };
        case ufeel::ProfileLoadResult::Missing:
            break;
        }
    }
    catch (const std::exception& error)
    {
        return {
            .loaded = false,
            .message = "Could not load " + std::string(kind) + " calibration: " + error.what(),
        };
    }
    return {};
}

auto joined(
    const std::optional<std::string>& first, const std::optional<std::string>& second
) -> std::string
{
    if (first && second)
    {
        return *first + ". " + *second;
    }
    return first.value_or(second.value_or(""));
}

auto widestLabel(
    std::string_view first, std::string_view second
) -> float
{
    return std::max(ui::measure(first), ui::measure(second)) + buttonPadding;
}

} // namespace

Harness::Harness(
    std::filesystem::path packageDirectory
)
    : window_(initialWidth, initialHeight, "UFeel Integration Test (C++)")
    , packageDirectory_(std::move(packageDirectory))
    , eyeTrackingProfiles_(ufeel::EyeTrackingCalibrationProfileStore::createDefault())
    , emotionProfiles_(ufeel::EmotionCalibrationProfileStore::createDefault())
{
    startSession(language_);
}

void Harness::startSession(
    ufeel::SpeechLanguage language
)
{
    showLoading(language);
    ufeel::Processor processor(ufeel::PackageLayout::fromRoot(packageDirectory_, language));
    const auto eyeTrackingProfile = loadProfile(eyeTrackingProfiles_, processor, "eye-tracking");
    const auto emotionProfile = loadProfile(emotionProfiles_, processor, "emotion");
    emotionCalibrated_ = emotionProfile.loaded;
    idleStatus_ = joined(eyeTrackingProfile.message, emotionProfile.message);

    session_ = std::make_unique<ufeel::Session>(
        std::move(processor),
        ufeel::SessionOptions{
            .onFrameCaptured = [this](ufeel::Processor& frameSource) -> void {
                camera_.capture(frameSource);
            },
            .onMicrophonesChanged = [this]() -> void { microphonesChanged_ = true; },
        }
    );
    eyeTrackingCalibration_ = std::make_unique<ufeel::EyeTrackingCalibration>(
        *session_, eyeTrackingOverlay_, &eyeTrackingProfiles_
    );
    emotionCalibration_ =
        std::make_unique<ufeel::EmotionCalibration>(*session_, emotionOverlay_, &emotionProfiles_);
    snapshot_ = session_->latest();
    language_ = language;

    session_->demand().pin(ufeel::allDetectionTypes & ~ufeel::DetectionType::SpeechToText);
    session_->start();
    refreshMicrophones();
}

void Harness::showLoading(
    ufeel::SpeechLanguage language
)
{
    BeginDrawing();
    ClearBackground(ui::color::background);
    ui::centeredText(
        "Loading models (speech: " + std::string(languageName(language)) + ")...",
        (static_cast<float>(GetScreenHeight()) - loadingSize) / 2.0F,
        loadingSize,
        ui::color::text
    );
    EndDrawing();
}

void Harness::run()
{
    while (!WindowShouldClose())
    {
        update();
        BeginDrawing();
        draw();
        EndDrawing();
    }
}

void Harness::update()
{
    if (const auto language = std::exchange(requestedLanguage_, std::nullopt))
    {
        switchLanguage(*language);
    }

    snapshot_ = session_->latest();
    camera_.upload();

    for (int key = GetKeyPressed(); key != KEY_NULL; key = GetKeyPressed())
    {
        if (key == KEY_ESCAPE)
        {
            eyeTrackingCalibration_->cancel();
            emotionCalibration_->cancel();
        }
        if (key == KEY_D && snapshot_->eyeTracking.isValid())
        {
            correctEyeTrackingDrift();
        }
    }

    if (microphonesChanged_.exchange(false))
    {
        refreshMicrophones();
    }

    poll(pendingSpeech_, []() -> void {});
    poll(pendingMicrophones_, [this](std::vector<ufeel::Microphone> microphones) -> void {
        microphones_ = std::move(microphones);
    });
    poll(pendingSelection_, [this](bool selected) -> void {
        if (!selected)
        {
            idleStatus_ = "Microphone \"" + selectingName_ + "\" is no longer available";
            refreshMicrophones();
        }
    });
    poll(pendingDriftCorrection_, [this](bool corrected) -> void {
        idleStatus_ = corrected ? "Eye-tracking drift corrected toward the pointer"
                                : "No recent eye-tracking estimate to correct";
    });
    poll(pendingEmotionReset_, [this](bool profileRemoved) -> void {
        emotionCalibrated_ = false;
        emotionDiagnostics_ = "No emotion calibration yet.";
        idleStatus_ = profileRemoved
                          ? "Emotion calibration reset: emotions come from the general model"
                          : "Emotion calibration reset, but its profile could not be deleted";
    });
    updateEyeTrackingCalibration();
    updateEmotionCalibration();
}

void Harness::draw()
{
    ClearBackground(ui::color::background);

    const auto width = static_cast<float>(GetScreenWidth());
    const auto height = static_cast<float>(GetScreenHeight());
    const bool interactive = !eyeTrackingOverlay_.isVisible();

    const float buttonsWidth = widestLabel(enableSpeechLabel, disableSpeechLabel) +
                               widestLabel(resetEmotionsLabel, resetEmotionsLabel) +
                               widestLabel(calibrateEmotionsLabel, cancelCalibrationLabel) +
                               widestLabel(calibrateEyeTrackingLabel, cancelCalibrationLabel) +
                               (3.0F * ui::spacing);
    const float statusWidth = width - (4.0F * ui::padding) - buttonsWidth - ui::spacing;
    const float barHeight =
        std::max(minimumBarHeight, ui::textHeight(status(), statusWidth) + (2.0F * ui::padding));

    const Rectangle bar{
        .x = ui::padding,
        .y = height - ui::padding - barHeight,
        .width = width - (2.0F * ui::padding),
        .height = barHeight,
    };
    const float contentHeight = bar.y - (2.0F * ui::padding);
    const Rectangle results{
        .x = width - ui::padding - resultsWidth,
        .y = ui::padding,
        .width = resultsWidth,
        .height = contentHeight,
    };
    const Rectangle camera{
        .x = ui::padding,
        .y = ui::padding,
        .width = results.x - (2.0F * ui::padding),
        .height = contentHeight,
    };

    drawCamera(camera);
    drawResults(results, interactive);
    drawBottomBar(bar, statusWidth, interactive);
    emotionOverlay_.draw(camera);

    if (eyeTrackingOverlay_.isVisible())
    {
        eyeTrackingOverlay_.draw();
    }
    else
    {
        drawGazeMarker();
    }
}

auto Harness::status() const -> std::string_view
{
    if (eyeTrackingOverlay_.isVisible())
    {
        return eyeTrackingOverlay_.status();
    }
    if (emotionOverlay_.isVisible())
    {
        return emotionOverlay_.status();
    }
    return snapshot_->message.empty() ? idleStatus_ : snapshot_->message;
}

auto Harness::calibrating() const -> bool
{
    return eyeTrackingCalibration_->isRunning() || emotionCalibration_->isRunning();
}

void Harness::drawCamera(
    Rectangle bounds
) const
{
    constexpr float inset = 8.0F;

    ui::card(bounds, ui::color::cameraCard);
    ui::title(
        "Camera", {.x = bounds.x + ui::padding, .y = bounds.y + ui::padding}, ui::color::lightText
    );

    const float top = bounds.y + ui::padding + ui::lineHeight + ui::spacing;
    const Rectangle view{
        .x = bounds.x + inset,
        .y = top,
        .width = bounds.width - (2.0F * inset),
        .height = bounds.y + bounds.height - inset - top,
    };
    ui::card(view, ui::color::cameraView);
    const std::optional<Rectangle> frame = camera_.draw(view);
    if (frame && snapshot_->emotions.face)
    {
        const ufeel::FaceBox& face = *snapshot_->emotions.face;
        DrawRectangleLinesEx(
            {.x = frame->x + (face.x * frame->width),
             .y = frame->y + (face.y * frame->height),
             .width = face.width * frame->width,
             .height = face.height * frame->height},
            2.0F,
            ui::color::faceOutline
        );
    }
}

void Harness::drawBottomBar(
    Rectangle bounds, float statusWidth, bool interactive
)
{
    ui::card(bounds);

    const float buttonY = bounds.y + ((bounds.height - buttonHeight) / 2.0F);
    float right = bounds.x + bounds.width - ui::padding;
    const auto nextButton = [&right, buttonY](float width) -> Rectangle {
        const Rectangle button{
            .x = right - width, .y = buttonY, .width = width, .height = buttonHeight};
        right = button.x - ui::spacing;
        return button;
    };
    const Rectangle eyeTracking =
        nextButton(widestLabel(calibrateEyeTrackingLabel, cancelCalibrationLabel));
    const Rectangle emotions =
        nextButton(widestLabel(calibrateEmotionsLabel, cancelCalibrationLabel));
    const Rectangle reset = nextButton(widestLabel(resetEmotionsLabel, resetEmotionsLabel));
    const Rectangle speech = nextButton(widestLabel(enableSpeechLabel, disableSpeechLabel));

    const std::string_view text = status();
    ui::text(
        text,
        {
            .x = bounds.x + ui::padding,
            .y = bounds.y + ((bounds.height - ui::textHeight(text, statusWidth)) / 2.0F),
        },
        statusWidth
    );

    const bool speechEnabled = session_->isSpeechToTextEnabled();
    if (ui::button(
            speech,
            speechEnabled ? disableSpeechLabel : enableSpeechLabel,
            interactive && !pendingSpeech_.valid()
        ))
    {
        pendingSpeech_ = session_->setSpeechToTextEnabled(!speechEnabled);
    }

    if (ui::button(
            reset,
            resetEmotionsLabel,
            interactive && emotionCalibrated_ && !calibrating() && !pendingEmotionReset_.valid()
        ))
    {
        resetEmotionCalibration();
    }

    const bool emotionRunning = emotionCalibration_->isRunning();
    if (ui::button(
            emotions,
            emotionRunning ? cancelCalibrationLabel : calibrateEmotionsLabel,
            interactive && !eyeTrackingCalibration_->isRunning()
        ))
    {
        toggleEmotionCalibration();
    }

    if (ui::button(
            eyeTracking,
            eyeTrackingCalibration_->isRunning() ? cancelCalibrationLabel
                                                 : calibrateEyeTrackingLabel,
            interactive && !emotionRunning
        ))
    {
        toggleEyeTrackingCalibration();
    }
}
