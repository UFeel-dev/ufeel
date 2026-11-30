#ifndef UFEEL_CALIBRATION_EMOTIONCALIBRATIONPRESENTER_HPP
#define UFEEL_CALIBRATION_EMOTIONCALIBRATIONPRESENTER_HPP

#include "ufeel/Model/EmotionResult.hpp"

#include <string_view>

namespace ufeel
{

class EmotionCalibrationPresenter
{
public:

    virtual ~EmotionCalibrationPresenter() = default;

    virtual void show() = 0;
    virtual void hide() = 0;
    virtual void showEmotion(Emotion emotion) = 0;
    virtual void showProgress(float fraction) = 0;
    virtual void showInstruction(std::string_view text) = 0;
    virtual void showStatus(std::string_view text) = 0;

protected:

    EmotionCalibrationPresenter() = default;
    EmotionCalibrationPresenter(const EmotionCalibrationPresenter&) = default;
    EmotionCalibrationPresenter(EmotionCalibrationPresenter&&) = default;
    auto operator=(const EmotionCalibrationPresenter&) -> EmotionCalibrationPresenter& = default;
    auto operator=(EmotionCalibrationPresenter&&) -> EmotionCalibrationPresenter& = default;
};

} // namespace ufeel

#endif // UFEEL_CALIBRATION_EMOTIONCALIBRATIONPRESENTER_HPP
