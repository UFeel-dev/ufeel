#include "TestHarness/EyeTrackingCalibrationOverlay.hpp"

#include "TestHarness/Ui.hpp"

#include <raylib.h>
#include <string_view>

namespace
{

constexpr float targetRadius = 14.0F;
constexpr float instructionTop = 36.0F;
constexpr float instructionSize = 30.0F;

} // namespace

void EyeTrackingCalibrationOverlay::show()
{
    visible_ = true;
}

void EyeTrackingCalibrationOverlay::hide()
{
    visible_ = false;
}

void EyeTrackingCalibrationOverlay::showTarget(
    float x, float y
)
{
    target_ = {.x = x, .y = y};
}

void EyeTrackingCalibrationOverlay::showInstruction(
    std::string_view text
)
{
    instruction_ = text;
}

void EyeTrackingCalibrationOverlay::showStatus(
    std::string_view text
)
{
    status_ = text;
}

auto EyeTrackingCalibrationOverlay::isVisible() const -> bool
{
    return visible_;
}

auto EyeTrackingCalibrationOverlay::status() const -> std::string_view
{
    return status_;
}

void EyeTrackingCalibrationOverlay::draw() const
{
    const auto width = static_cast<float>(GetScreenWidth());
    const auto height = static_cast<float>(GetScreenHeight());

    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), ui::color::overlay);
    ui::marker(
        {.x = target_.x * width, .y = target_.y * height},
        targetRadius,
        ui::color::eyeTrackingCalibrationTarget,
        ui::color::lightText
    );
    ui::centeredText(instruction_, instructionTop, instructionSize, ui::color::lightText);
    ui::centeredText(
        status_, instructionTop + instructionSize + ui::spacing, ui::fontSize, ui::color::border
    );
}
