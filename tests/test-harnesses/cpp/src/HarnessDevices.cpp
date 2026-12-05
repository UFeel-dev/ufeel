#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Configuration/PackageLayout.hpp"
#include "ufeel/Model/Camera.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Text/Text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <optional>
#include <raylib.h>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr int highWidth = 1280;
constexpr int highHeight = 720;

auto languageName(
    ufeel::SpeechLanguage language
) -> std::string
{
    switch (language)
    {
    case ufeel::SpeechLanguage::French:
        return "French";
    case ufeel::SpeechLanguage::English:
        return "English";
    case ufeel::SpeechLanguage::German:
        return "German";
    }
    return "Unknown";
}

auto cameraLabel(
    const ufeel::Camera& camera
) -> std::string
{
    return camera.isInfrared ? camera.name + " (infrared)" : camera.name;
}

} // namespace

auto Harness::drawDevicesTab(
    Vector2 position, float width, bool interactive
) -> float
{
    const bool video = !videoPath_.empty();
    std::vector<std::string> cameraLabels;
    std::ranges::transform(cameras_, std::back_inserter(cameraLabels), cameraLabel);

    std::vector<ui::Item> camera{
        ui::Heading{
            .text = "Camera",
            .action =
                ui::Action{
                    .label = "Refresh",
                    .enabled = interactive && !video && !pendingCameras_.valid(),
                    .onClick = [this]() -> void { refreshCameras(); },
                },
        },
        ui::List{
            .labels = std::move(cameraLabels),
            .selected = currentCamera(),
            .enabled = interactive && !video && !pendingCameraSelection_.valid(),
            .onSelect = [this](std::size_t index) -> void {
                const ufeel::Camera& chosen = cameras_.at(index);
                selectCamera(chosen.id, chosen.name);
            },
        },
        ui::Choice{
            .labels = {"Default", "High (1280x720 MJPG)"},
            .selected = highResolution_ ? 1U : 0U,
            .enabled = interactive && !video && !pendingCameraSelection_.valid(),
            .onSelect = [this](std::size_t index) -> void {
                highResolution_ = index == 1;
                const auto current = currentCamera();
                selectCamera(
                    selectedCameraId_, current ? cameras_.at(*current).name : std::string("default")
                );
            },
        },
    };
    if (video)
    {
        camera.emplace_back(
            ui::Paragraph{
                .text = "Playing " + videoPath_.filename().string() +
                        ", restart without --video to use a camera.",
                .color = ui::color::mutedText,
            }
        );
    }

    std::vector<std::string> microphoneLabels{ufeel::text::defaultMicrophone(microphones_)};
    std::ranges::transform(
        microphones_,
        std::back_inserter(microphoneLabels),
        [](const ufeel::Microphone& microphone) -> std::string { return microphone.name; }
    );
    const std::string selectedMicrophone = session_->selectedMicrophoneId();
    const auto listed = std::ranges::find(microphones_, selectedMicrophone, &ufeel::Microphone::id);
    const std::array<ui::Item, 2> microphone{
        ui::Heading{
            .text = "Microphone",
            .action =
                ui::Action{
                    .label = "Refresh",
                    .enabled = interactive && !pendingMicrophones_.valid(),
                    .onClick = [this]() -> void { refreshMicrophones(); },
                },
        },
        ui::List{
            .labels = std::move(microphoneLabels),
            .selected = listed == microphones_.end()
                            ? 0U
                            : static_cast<std::size_t>(listed - microphones_.begin()) + 1U,
            .enabled = interactive && !pendingMicrophoneSelection_.valid(),
            .onSelect = [this](std::size_t index) -> void {
                selectingMicrophoneName_ = index == 0 ? "default" : microphones_.at(index - 1).name;
                pendingMicrophoneSelection_ =
                    session_->selectMicrophone(index == 0 ? "" : microphones_.at(index - 1).id);
            },
        },
    };

    std::vector<std::string> languageLabels;
    std::ranges::transform(languages_, std::back_inserter(languageLabels), languageName);
    const bool speechSupported =
        ufeel::hasAny(session_->supportedFeatures(), ufeel::DetectionType::SpeechToText);
    const auto shownLanguage = pendingLanguage_.valid() ? requestedLanguage_ : language_;
    std::string model = "The package has no French speech model, speech is off.";
    if (speechSupported)
    {
        model = (pendingLanguage_.valid() ? "Loading " : "Model: ") +
                layout_.speechModelPathFor(shownLanguage).filename().string();
    }
    const std::array<ui::Item, 3> language{
        ui::Heading{.text = "Speech language", .action = std::nullopt},
        ui::Choice{
            .labels = std::move(languageLabels),
            .selected = static_cast<std::size_t>(
                std::ranges::find(languages_, shownLanguage) - languages_.begin()
            ),
            .enabled = interactive && speechSupported && !pendingLanguage_.valid(),
            .onSelect = [this](std::size_t index) -> void { switchLanguage(languages_.at(index)); },
        },
        ui::Paragraph{.text = model, .color = ui::color::mutedText},
    };

    float height = ui::panel(position, width, camera) + ui::spacing;
    height +=
        ui::panel({.x = position.x, .y = position.y + height}, width, microphone) + ui::spacing;
    if (!languages_.empty())
    {
        height += ui::panel({.x = position.x, .y = position.y + height}, width, language);
    }
    return height;
}

auto Harness::cameraSource() const -> std::string
{
    std::string source = videoPath_.filename().string();
    if (videoPath_.empty())
    {
        const auto current = currentCamera();
        source = current ? cameras_.at(*current).name : "Camera";
    }

    if (const auto size = camera_.frameSize())
    {
        source += " | " + std::to_string(size->width) + "x" + std::to_string(size->height);
    }
    if (videoPath_.empty())
    {
        source += highResolution_ ? " | High" : " | Default";
    }
    return source;
}

auto Harness::currentCamera() const -> std::optional<std::size_t>
{
    const auto found = std::ranges::find_if(cameras_, [this](const ufeel::Camera& camera) -> bool {
        return selectedCameraId_.empty() ? camera.isDefault : camera.id == selectedCameraId_;
    });
    if (found == cameras_.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - cameras_.begin());
}

void Harness::refreshCameras()
{
    if (!pendingCameras_.valid())
    {
        pendingCameras_ = session_->cameras();
    }
}

void Harness::selectCamera(
    const std::string& id, const std::string& name
)
{
    selectingCameraId_ = id;
    selectingCameraName_ = name;
    pendingCameraSelection_ = session_->selectCamera({
        .id = id,
        .width = highResolution_ ? highWidth : 0,
        .height = highResolution_ ? highHeight : 0,
        .format = highResolution_ ? ufeel::CameraFormat::Mjpg : ufeel::CameraFormat::Any,
    });
}

void Harness::refreshMicrophones()
{
    if (!pendingMicrophones_.valid())
    {
        pendingMicrophones_ = session_->microphones();
    }
}

void Harness::switchLanguage(
    ufeel::SpeechLanguage language
)
{
    requestedLanguage_ = language;
    pendingLanguage_ = session_->setSpeechModel(layout_.speechModelPathFor(language));
}
