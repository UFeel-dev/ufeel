#include "TestHarness/Harness.hpp"

#include "TestHarness/Ui.hpp"
#include "ufeel/Calibration/EmotionCalibration.hpp"
#include "ufeel/Calibration/EyeTrackingCalibration.hpp"
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp"
#include "ufeel/Configuration/PackageLayout.hpp"
#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Model/Camera.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Native/Version.hpp"
#include "ufeel/Pipeline/Clock.hpp"
#include "ufeel/Pipeline/Session.hpp"
#include "ufeel/Pipeline/Snapshot.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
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
constexpr float panelWidth = 400.0F;
constexpr float tabHeight = 36.0F;
constexpr float minimumBarHeight = 64.0F;
constexpr float loadingSize = 30.0F;
constexpr float scrollStep = 40.0F;
constexpr float scrollbarWidth = 6.0F;
constexpr float markerRadius = 12.0F;
constexpr float cameraInset = 8.0F;

constexpr std::size_t handTrackingTab = 5;
constexpr std::array<std::string_view, 8> tabLabels{
    "Devices",
    "Emotions",
    "Eye tracking",
    "Speech",
    "Heart rate",
    "Hand tracking",
    "Body tracking",
    "Face recognition",
};
constexpr std::array tabKeys{
    KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE, KEY_SIX, KEY_SEVEN, KEY_EIGHT};
constexpr std::array tabKeypadKeys{
    KEY_KP_1, KEY_KP_2, KEY_KP_3, KEY_KP_4, KEY_KP_5, KEY_KP_6, KEY_KP_7, KEY_KP_8};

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

auto timing(
    std::string_view feature, const ufeel::FeatureTiming& timing
) -> std::string
{
    if (timing.capturedAt == ufeel::Clock::time_point{})
    {
        return std::string(feature) + " -";
    }
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(timing.processingTime).count();
    return std::string(feature) + " " + std::to_string(milliseconds) + " ms";
}

} // namespace

Harness::Harness(
    const std::filesystem::path& packageDirectory, std::filesystem::path videoPath
)
    : window_(initialWidth, initialHeight, "UFeel Integration Test (C++)")
    , layout_(ufeel::PackageLayout::fromRoot(packageDirectory))
    , videoPath_(std::move(videoPath))
    , eyeTrackingProfiles_(ufeel::EyeTrackingCalibrationProfileStore::createDefault())
    , emotionProfiles_(ufeel::EmotionCalibrationProfileStore::createDefault())
{
    for (const auto language :
         {ufeel::SpeechLanguage::French,
          ufeel::SpeechLanguage::English,
          ufeel::SpeechLanguage::German})
    {
        if (!layout_.speechModelPathFor(language).empty())
        {
            languages_.push_back(language);
        }
    }
    startSession();
}

void Harness::startSession()
{
    showLoading();
    ufeel::Processor processor(
        layout_,
        videoPath_.empty() ? ufeel::FrameSource::camera(0)
                           : ufeel::FrameSource::videoFile(videoPath_.string(), true)
    );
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

    session_->demand().pin(
        ufeel::allDetectionTypes &
        ~(ufeel::DetectionType::SpeechToText | ufeel::DetectionType::FaceRecognition)
    );
    session_->start();
    if (videoPath_.empty())
    {
        refreshCameras();
    }
    refreshMicrophones();
}

void Harness::showLoading()
{
    BeginDrawing();
    ClearBackground(ui::color::background);
    ui::centeredText(
        "Loading models...",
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
    snapshot_ = session_->latest();
    camera_.upload();
    handleKeys();

    if (microphonesChanged_.exchange(false))
    {
        refreshMicrophones();
    }

    pollPending();
    updateEyeTrackingCalibration();
    updateEmotionCalibration();
}

void Harness::handleKeys()
{
    for (int key = GetKeyPressed(); key != KEY_NULL; key = GetKeyPressed())
    {
        if (key == KEY_ESCAPE)
        {
            ui::clearTextFocus();
            eyeTrackingCalibration_->cancel();
            emotionCalibration_->cancel();
            continue;
        }
        if (ui::hasTextFocus() || eyeTrackingOverlay_.isVisible())
        {
            continue;
        }
        for (std::size_t tab = 0; tab < tabLabels.size(); ++tab)
        {
            if (key == tabKeys.at(tab) || key == tabKeypadKeys.at(tab))
            {
                selectTab(tab);
            }
        }
        if (key == KEY_D && snapshot_->eyeTracking.isValid())
        {
            correctEyeTrackingDrift();
        }
    }
}

void Harness::selectTab(
    std::size_t tab
)
{
    tab_ = tab;
    panelScroll_ = 0.0F;
    ui::clearTextFocus();
}

void Harness::pollPending()
{
    poll(pendingSpeech_, []() -> void {});
    poll(pendingCameras_, [this](std::vector<ufeel::Camera> cameras) -> void {
        cameras_ = std::move(cameras);
    });
    poll(pendingCameraSelection_, [this](bool selected) -> void {
        if (selected)
        {
            selectedCameraId_ = selectingCameraId_;
        }
        else
        {
            idleStatus_ = "Camera \"" + selectingCameraName_ + "\" is no longer available";
        }
        refreshCameras();
    });
    poll(pendingMicrophones_, [this](std::vector<ufeel::Microphone> microphones) -> void {
        microphones_ = std::move(microphones);
    });
    poll(pendingMicrophoneSelection_, [this](bool selected) -> void {
        if (!selected)
        {
            idleStatus_ = "Microphone \"" + selectingMicrophoneName_ + "\" is no longer available";
            refreshMicrophones();
        }
    });
    poll(pendingLanguage_, [this](bool loaded) -> void {
        if (!loaded)
        {
            idleStatus_ = "Cannot load the speech model " +
                          layout_.speechModelPathFor(requestedLanguage_).string();
            return;
        }
        language_ = requestedLanguage_;
        vocabularyStatus_ = "Free dictation, the model change cleared the vocabulary";
    });
    poll(pendingVocabulary_, [this](std::vector<std::string> unknown) -> void {
        if (requestedPhrases_ == 0)
        {
            vocabularyStatus_ = "Free dictation";
        }
        else if (unknown.size() == requestedPhrases_)
        {
            vocabularyStatus_ =
                "No phrase uses only words of the speech model, vocabulary unchanged";
        }
        else
        {
            vocabularyStatus_ = std::to_string(requestedPhrases_ - unknown.size()) + " phrases";
            for (std::size_t index = 0; index < unknown.size(); ++index)
            {
                vocabularyStatus_ +=
                    (index == 0 ? ". Not in the model: " : ", ") + unknown.at(index);
            }
        }
    });
    poll(pendingPairingCode_, [this]() -> void {
        pairingStatus_ = requestedPairingCode_.empty() ? "Every watch is accepted"
                                                       : "Only the watch sending code " +
                                                             requestedPairingCode_ + " is accepted";
    });
    poll(pendingHeadWeight_, []() -> void {});
    poll(pendingMaxHands_, []() -> void {});
    poll(pendingPeople_, []() -> void {});
    poll(pendingDriftReset_, [this]() -> void {
        idleStatus_ = "Eye-tracking drift correction reset";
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
}

void Harness::draw()
{
    ClearBackground(ui::color::background);

    const auto width = static_cast<float>(GetScreenWidth());
    const auto height = static_cast<float>(GetScreenHeight());
    const bool interactive = !eyeTrackingOverlay_.isVisible();

    const float statusWidth = width - (4.0F * ui::padding);
    const float barHeight = std::max(
        minimumBarHeight,
        ui::textHeight(status(), statusWidth) + (2.0F * ui::lineHeight) + (2.0F * ui::padding)
    );

    const Rectangle header{
        .x = ui::padding,
        .y = ui::padding,
        .width = width - (2.0F * ui::padding),
        .height = tabHeight,
    };
    const Rectangle bar{
        .x = ui::padding,
        .y = height - ui::padding - barHeight,
        .width = width - (2.0F * ui::padding),
        .height = barHeight,
    };
    const float contentTop = header.y + header.height + ui::spacing;
    const float contentHeight = bar.y - ui::padding - contentTop;
    const Rectangle panel{
        .x = width - ui::padding - panelWidth,
        .y = contentTop,
        .width = panelWidth,
        .height = contentHeight,
    };
    const Rectangle camera{
        .x = ui::padding,
        .y = contentTop,
        .width = panel.x - (2.0F * ui::padding),
        .height = contentHeight,
    };

    if (const auto chosen = ui::tabs(header, tabLabels, tab_, interactive);
        chosen && *chosen != tab_)
    {
        selectTab(*chosen);
    }
    drawCamera(camera);
    drawPanel(panel, interactive);
    drawBottomBar(bar);
    emotionOverlay_.draw(camera);

    if (eyeTrackingOverlay_.isVisible())
    {
        eyeTrackingOverlay_.draw();
    }
    else
    {
        drawGazeMarker();
        if (tab_ == handTrackingTab)
        {
            drawHandPointer();
        }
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

auto Harness::libraryText() const -> std::string
{
    constexpr std::array<std::pair<ufeel::DetectionType, std::string_view>, 7> features{{
        {ufeel::DetectionType::Emotions, "emotions"},
        {ufeel::DetectionType::EyeTracking, "eye tracking"},
        {ufeel::DetectionType::HandTracking, "hand tracking"},
        {ufeel::DetectionType::BodyTracking, "body tracking"},
        {ufeel::DetectionType::FaceRecognition, "face recognition"},
        {ufeel::DetectionType::SpeechToText, "speech"},
        {ufeel::DetectionType::HeartRate, "heart rate"},
    }};

    const ufeel::DetectionType supported = session_->supportedFeatures();
    std::string names;
    for (const auto& [feature, name] : features)
    {
        if (ufeel::hasAny(supported, feature))
        {
            names += (names.empty() ? "" : ", ") + std::string(name);
        }
    }
    return "UFeel " + ufeel::nativeVersion() + " | " + (names.empty() ? "no feature" : names);
}

auto Harness::timingsText() const -> std::string
{
    return timing("emotions", snapshot_->emotionsTiming) + " | " +
           timing("eye tracking", snapshot_->eyeTrackingTiming) + " | " +
           timing("hand tracking", snapshot_->handTrackingTiming) + " | " +
           timing("body tracking", snapshot_->bodyTrackingTiming) + " | " +
           timing("face recognition", snapshot_->faceRecognitionTiming) + " | " +
           timing("speech", snapshot_->speechToTextTiming) + " | " +
           timing("heart rate", snapshot_->heartRateTiming);
}

void Harness::drawCamera(
    Rectangle bounds
) const
{
    ui::card(bounds, ui::color::cameraCard);
    const Vector2 titlePosition{.x = bounds.x + ui::padding, .y = bounds.y + ui::padding};
    ui::title("Camera", titlePosition, ui::color::lightText);

    const std::string source = cameraSource();
    const float sourceWidth = ui::measure(source);
    ui::text(
        source,
        {.x = bounds.x + bounds.width - ui::padding - sourceWidth, .y = titlePosition.y},
        sourceWidth + 1.0F,
        ui::color::cameraSource
    );

    const float top = bounds.y + ui::padding + ui::lineHeight + ui::spacing;
    const Rectangle view{
        .x = bounds.x + cameraInset,
        .y = top,
        .width = bounds.width - (2.0F * cameraInset),
        .height = bounds.y + bounds.height - cameraInset - top,
    };
    ui::card(view, ui::color::cameraView);
    const std::optional<Rectangle> frame = camera_.draw(view);
    if (frame && snapshot_->emotions.face)
    {
        const ufeel::FaceBox& face = *snapshot_->emotions.face;
        DrawRectangleLinesEx(
            {.x = frame->x + ((1.0F - face.x - face.width) * frame->width),
             .y = frame->y + (face.y * frame->height),
             .width = face.width * frame->width,
             .height = face.height * frame->height},
            2.0F,
            ui::color::faceOutline
        );
    }
    if (frame)
    {
        drawBody(*frame);
        drawHands(*frame);
    }
}

void Harness::drawPanel(
    Rectangle bounds, bool interactive
)
{
    if (interactive && CheckCollisionPointRec(GetMousePosition(), bounds))
    {
        panelScroll_ -= GetMouseWheelMove() * scrollStep;
    }
    panelScroll_ = ui::scrollbar(
        {.x = bounds.x + bounds.width + ((ui::padding - scrollbarWidth) / 2.0F),
         .y = bounds.y,
         .width = scrollbarWidth,
         .height = bounds.height},
        panelScroll_,
        panelHeight_,
        interactive
    );

    const ui::Clip clip(bounds);
    const Vector2 position{.x = bounds.x, .y = bounds.y - panelScroll_};
    switch (tab_)
    {
    case 0:
        panelHeight_ = drawDevicesTab(position, bounds.width, interactive);
        break;
    case 1:
        panelHeight_ = drawEmotionsTab(position, bounds.width, interactive);
        break;
    case 2:
        panelHeight_ = drawEyeTrackingTab(position, bounds.width, interactive);
        break;
    case 3:
        panelHeight_ = drawSpeechTab(position, bounds.width, interactive);
        break;
    case 4:
        panelHeight_ = drawHeartRateTab(position, bounds.width, interactive);
        break;
    case 5:
        panelHeight_ = drawHandTrackingTab(position, bounds.width, interactive);
        break;
    case 6:
        panelHeight_ = drawBodyTrackingTab(position, bounds.width);
        break;
    default:
        panelHeight_ = drawFaceRecognitionTab(position, bounds.width, interactive);
        break;
    }
}

void Harness::drawBottomBar(
    Rectangle bounds
) const
{
    ui::card(bounds);

    const float left = bounds.x + ui::padding;
    const float textWidth = bounds.width - (2.0F * ui::padding);
    const float infoTop = bounds.y + bounds.height - ui::padding - (2.0F * ui::lineHeight);
    ui::text(status(), {.x = left, .y = bounds.y + ui::padding}, textWidth);
    ui::text(libraryText(), {.x = left, .y = infoTop}, textWidth, ui::color::mutedText);
    ui::text(
        timingsText(), {.x = left, .y = infoTop + ui::lineHeight}, textWidth, ui::color::mutedText
    );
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
