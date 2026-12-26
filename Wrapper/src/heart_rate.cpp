#include "DataProcessor.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "ufeel.h"

#include <cstdint>
#include <new>
#include <optional>
#include <string>

using ufeel::internal::guarded;
using ufeel::internal::guardedFeature;
using ufeel::internal::guardedVoid;
using ufeel::internal::toUFeelStatus;

namespace
{

auto toUFeelHeartRateStatus(
    HeartRateStatus status
) -> int32_t
{
    switch (status)
    {
    case HeartRateStatus::JsonParseError:
        return UFEEL_HEARTRATE_STATUS_JSON_PARSE_ERROR;
    case HeartRateStatus::JsonParseOutOfRange:
        return UFEEL_HEARTRATE_STATUS_JSON_PARSE_OUT_OF_RANGE;
    case HeartRateStatus::RequestFailed:
        return UFEEL_HEARTRATE_STATUS_REQUEST_FAILED;
    case HeartRateStatus::Valid:
        return UFEEL_HEARTRATE_STATUS_VALID;
    case HeartRateStatus::NoData:
        return UFEEL_HEARTRATE_STATUS_NO_DATA;
    case HeartRateStatus::WrongPairingCode:
        return UFEEL_HEARTRATE_STATUS_WRONG_PAIRING_CODE;
    }
    return UFEEL_HEARTRATE_STATUS_INTERNAL_ERROR;
}

} // namespace

extern "C" {

auto ufeel_get_heart_rate_variability(
    UFeelProcessor* processor, float* rmssdMilliseconds
) -> int32_t
{
    return guardedFeature<HeartRate>(
        "ufeel_get_heart_rate_variability",
        processor,
        rmssdMilliseconds != nullptr,
        [rmssdMilliseconds](ufeel::internal::ProcessorBackend& backend) -> int32_t {
            const auto variability = backend.getHeartRateVariability();
            if (!variability)
            {
                return UFEEL_STATUS_NO_HEARTRATE;
            }
            *rmssdMilliseconds = static_cast<float>(*variability);
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_set_heart_rate_pairing_code(
    UFeelProcessor* processor, const char* utf8Code
) -> int32_t
{
    return guardedFeature<HeartRate>(
        "ufeel_set_heart_rate_pairing_code",
        processor,
        [utf8Code](ufeel::internal::ProcessorBackend& backend) -> int32_t {
            return toUFeelStatus(
                backend.setHeartRatePairingCode(utf8Code != nullptr ? utf8Code : std::string())
            );
        }
    );
}

auto ufeel_update_heart_rate(
    UFeelProcessor* processor
) -> int32_t
{
    return guarded(
        "ufeel_update_heart_rate", int32_t{UFEEL_STATUS_INTERNAL_ERROR}, [processor] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            const auto updateStatus = processor->processor->updateHeartRate();
            if (updateStatus != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(updateStatus);
            }

            return processor->processor->getHeartRate().status == HeartRateStatus::Valid
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_NO_HEARTRATE;
        }
    );
}

auto ufeel_get_heart_rate_result(
    UFeelProcessor* processor, UFeelHeartRateResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_heart_rate_result",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, result] -> UFeelStatus {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            if (result == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }

            *result = {};
            if (!processor->processor->isSupported(HeartRate))
            {
                result->status = UFEEL_HEARTRATE_STATUS_UNSUPPORTED_FEATURE;
                return UFEEL_STATUS_NO_HEARTRATE;
            }

            const auto heartrate = processor->processor->getHeartRate();

            result->status = toUFeelHeartRateStatus(heartrate.status);
            result->bpm = heartrate.bpm;

            return heartrate.status == HeartRateStatus::Valid ? UFEEL_STATUS_OK
                                                              : UFEEL_STATUS_NO_HEARTRATE;
        }
    );
}

auto ufeel_create_heart_rate_result() -> UFeelHeartRateResult*
{
    return guarded(
        "ufeel_create_heart_rate_result",
        static_cast<UFeelHeartRateResult*>(nullptr),
        [] -> UFeelHeartRateResult* {
            auto* result = new UFeelHeartRateResult{};
            *result = {};

            return result;
        }
    );
}

void ufeel_free_heart_rate_result(
    UFeelHeartRateResult* heartrate
)
{
    guardedVoid("ufeel_free_heart_rate_result", [heartrate] -> void {
        if (heartrate == nullptr)
        {
            return;
        }

        delete heartrate;
    });
}
}
