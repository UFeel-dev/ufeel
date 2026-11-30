#ifndef UFEEL_CALIBRATION_CALIBRATIONOUTCOME_HPP
#define UFEEL_CALIBRATION_CALIBRATIONOUTCOME_HPP

#include <cstdint>

namespace ufeel
{

enum class CalibrationOutcome : std::uint8_t
{
    Succeeded,
    Failed,
    Cancelled,
};

} // namespace ufeel

#endif // UFEEL_CALIBRATION_CALIBRATIONOUTCOME_HPP
