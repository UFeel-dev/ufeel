#include "TestHarness/EmotionCalibrationOverlay.hpp"

#include "TestHarness/Ui.hpp"
#include "ufeel/Model/EmotionResult.hpp"

#include <raylib.h>
#include <string_view>

namespace
{

constexpr float bannerInset = 24.0F;
constexpr float bannerTop = 48.0F;
constexpr float emotionSize = 40.0F;
constexpr float progressHeight = 10.0F;

} // namespace

void EmotionCalibrationOverlay::show()
{
    visible_ = true;
}

void EmotionCalibrationOverlay::hide()
{
    visible_ = false;
}

void EmotionCalibrationOverlay::showEmotion(
    ufeel::Emotion emotion
)
{
    emotion_ = emotion;
}

void EmotionCalibrationOverlay::showProgress(
    float fraction
)
{
    progress_ = fraction;
}

void EmotionCalibrationOverlay::showInstruction(
    std::string_view text
)
{
    instruction_ = text;
}

void EmotionCalibrationOverlay::showStatus(
    std::string_view text
)
{
    status_ = text;
}

auto EmotionCalibrationOverlay::isVisible() const -> bool
{
    return visible_;
}

auto EmotionCalibrationOverlay::status() const -> std::string_view
{
    return status_;
}

void EmotionCalibrationOverlay::draw(
    Rectangle camera
) const
{
    if (!visible_)
    {
        return;
    }

    const float width = camera.width - (2.0F * bannerInset);
    const float textWidth = width - (2.0F * ui::padding);
    const float height = (3.0F * ui::padding) + emotionSize + ui::spacing +
                         ui::textHeight(instruction_, textWidth) + progressHeight;
    const Rectangle banner{
        .x = camera.x + bannerInset, .y = camera.y + bannerTop, .width = width, .height = height};

    ui::card(banner, ui::color::overlay);
    float y = banner.y + ui::padding;
    ui::centeredText(ufeel::toString(emotion_), banner, y, emotionSize, ui::color::lightText);
    y += emotionSize + ui::spacing;
    y += ui::text(
        instruction_, {.x = banner.x + ui::padding, .y = y}, textWidth, ui::color::lightText
    );
    ui::progressBar(
        {.x = banner.x + ui::padding,
         .y = y + ui::padding,
         .width = textWidth,
         .height = progressHeight},
        progress_,
        ui::color::emotionCalibrationProgress
    );
}
