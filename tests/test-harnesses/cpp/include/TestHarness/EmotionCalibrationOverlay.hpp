#ifndef TESTHARNESS_EMOTIONCALIBRATIONOVERLAY_HPP
#define TESTHARNESS_EMOTIONCALIBRATIONOVERLAY_HPP

#include "ufeel/Calibration/EmotionCalibrationPresenter.hpp"
#include "ufeel/Model/EmotionResult.hpp"

#include <raylib.h>
#include <string>
#include <string_view>

class EmotionCalibrationOverlay final : public ufeel::EmotionCalibrationPresenter
{
public:

    void show() override;
    void hide() override;
    void showEmotion(ufeel::Emotion emotion) override;
    void showProgress(float fraction) override;
    void showInstruction(std::string_view text) override;
    void showStatus(std::string_view text) override;

    [[nodiscard]] auto isVisible() const -> bool;
    [[nodiscard]] auto status() const -> std::string_view;
    void draw(Rectangle camera) const;

private:

    bool visible_ = false;
    ufeel::Emotion emotion_ = ufeel::Emotion::Neutral;
    float progress_ = 0.0F;
    std::string instruction_;
    std::string status_;
};

#endif // TESTHARNESS_EMOTIONCALIBRATIONOVERLAY_HPP
