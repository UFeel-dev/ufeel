#ifndef UFEEL_MODEL_HEARTRATERESULT_HPP
#define UFEEL_MODEL_HEARTRATERESULT_HPP

#include "ufeel.h"

#include <cstdint>
#include <optional>

namespace ufeel
{

enum class HeartRateStatus : std::uint8_t
{
    InternalError = UFEEL_HEARTRATE_STATUS_INTERNAL_ERROR,
    UnsupportedFeature = UFEEL_HEARTRATE_STATUS_UNSUPPORTED_FEATURE,
    JsonParseError = UFEEL_HEARTRATE_STATUS_JSON_PARSE_ERROR,
    JsonParseOutOfRange = UFEEL_HEARTRATE_STATUS_JSON_PARSE_OUT_OF_RANGE,
    RequestFailed = UFEEL_HEARTRATE_STATUS_REQUEST_FAILED,
    Valid = UFEEL_HEARTRATE_STATUS_VALID,
    NoData = UFEEL_HEARTRATE_STATUS_NO_DATA,
    WrongPairingCode = UFEEL_HEARTRATE_STATUS_WRONG_PAIRING_CODE,
};

struct HeartRateResult
{
    HeartRateStatus status = HeartRateStatus::NoData;
    std::uint32_t bpm = 0;
    /** RMSSD of the last minute's RR intervals, which drops under stress. Bluetooth sources only.
     */
    std::optional<float> variabilityMilliseconds;

    [[nodiscard]] auto isValid() const -> bool
    {
        return status == HeartRateStatus::Valid;
    }
};

} // namespace ufeel

#endif // UFEEL_MODEL_HEARTRATERESULT_HPP
