#ifndef TESTHARNESS_EYETRACKINGCALIBRATIONOVERLAY_HPP
#define TESTHARNESS_EYETRACKINGCALIBRATIONOVERLAY_HPP

#include "ufeel/Calibration/EyeTrackingCalibrationPresenter.hpp"

#include <raylib.h>
#include <string>
#include <string_view>

class EyeTrackingCalibrationOverlay final : public ufeel::EyeTrackingCalibrationPresenter
{
public:

    void show() override;
    void hide() override;
    void showTarget(float x, float y) override;
    void showInstruction(std::string_view text) override;
    void showStatus(std::string_view text) override;

    [[nodiscard]] auto isVisible() const -> bool;
    [[nodiscard]] auto status() const -> std::string_view;
    void draw() const;

private:

    bool visible_ = false;
    Vector2 target_{.x = 0.5F, .y = 0.5F};
    std::string instruction_;
    std::string status_;
};

#endif // TESTHARNESS_EYETRACKINGCALIBRATIONOVERLAY_HPP
