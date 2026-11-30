#ifndef UFEEL_CALIBRATION_EYETRACKINGCALIBRATIONPRESENTER_HPP
#define UFEEL_CALIBRATION_EYETRACKINGCALIBRATIONPRESENTER_HPP

#include <string_view>

namespace ufeel
{

class EyeTrackingCalibrationPresenter
{
public:

    virtual ~EyeTrackingCalibrationPresenter() = default;

    virtual void show() = 0;
    virtual void hide() = 0;
    virtual void showTarget(float x, float y) = 0;
    virtual void showInstruction(std::string_view text) = 0;
    virtual void showStatus(std::string_view text) = 0;

protected:

    EyeTrackingCalibrationPresenter() = default;
    EyeTrackingCalibrationPresenter(const EyeTrackingCalibrationPresenter&) = default;
    EyeTrackingCalibrationPresenter(EyeTrackingCalibrationPresenter&&) = default;
    auto operator=(const EyeTrackingCalibrationPresenter&)
        -> EyeTrackingCalibrationPresenter& = default;
    auto operator=(EyeTrackingCalibrationPresenter&&) -> EyeTrackingCalibrationPresenter& = default;
};

} // namespace ufeel

#endif // UFEEL_CALIBRATION_EYETRACKINGCALIBRATIONPRESENTER_HPP
