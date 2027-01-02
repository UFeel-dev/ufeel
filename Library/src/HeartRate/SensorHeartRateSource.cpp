#include "HeartRate/SensorHeartRateSource.hpp"

#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Utils/Log.hpp"
#include "cpr/api.h"
#include "cpr/cprtypes.h"
#include "cpr/proxies.h"
#include "cpr/redirect.h"
#include "cpr/response.h"
#include "cpr/timeout.h"
#include "nlohmann/json.hpp"
#include "nlohmann/json_fwd.hpp"

#include <chrono>
#include <cstdint>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

namespace
{

constexpr auto kPollInterval = std::chrono::milliseconds(200);
constexpr auto kRequestTimeout = std::chrono::milliseconds(500);

constexpr auto failureReason(
    HeartRateStatus status
) noexcept -> std::string_view
{
    switch (status)
    {
    case HeartRateStatus::RequestFailed:
        return "failed request";
    case HeartRateStatus::JsonParseError:
        return "invalid JSON";
    case HeartRateStatus::JsonParseOutOfRange:
        return "missing or out-of-range bpm";
    case HeartRateStatus::Valid:
    case HeartRateStatus::NoData:
    case HeartRateStatus::WrongPairingCode:
        break;
    }
    return "unknown error";
}

} // namespace

SensorHeartRateSource::SensorHeartRateSource(
    std::string url
)
    : url_(std::move(url))
    , worker_([this](const std::stop_token& stop) -> void { run(stop); })
{
}

auto SensorHeartRateSource::read() const -> HeartRateResult
{
    return latest_.get();
}

void SensorHeartRateSource::run(
    const std::stop_token& stop
)
{
    while (!stop.stop_requested())
    {
        const HeartRateResult result = poll();
        latest_.set(result);

        if (result.status == HeartRateStatus::Valid)
        {
            if (!activeFailureReason_.empty())
            {
                logMessage(LogLevel::Info, "Heart-rate sensor ", url_, " recovered");
                activeFailureReason_ = {};
            }
            hasEverSucceeded_ = true;
        }
        else if (hasEverSucceeded_)
        {
            const std::string_view reason = failureReason(result.status);
            if (reason != activeFailureReason_)
            {
                logMessage(LogLevel::Warning, "Heart-rate sensor ", url_, " failed: ", reason);
                activeFailureReason_ = reason;
            }
        }

        std::this_thread::sleep_for(kPollInterval);
    }
}

auto SensorHeartRateSource::poll() const -> HeartRateResult
{
    cpr::Response const r = cpr::Get(
        cpr::Url{url_},
        cpr::Timeout{kRequestTimeout},
        cpr::Redirect{false},
        cpr::Proxies{{"no_proxy", "*"}}
    );

    HeartRateResult result = {.bpm = 0, .status = HeartRateStatus::Valid};

    if (r.status_code == 200)
    {
        try
        {
            const auto bpm = nlohmann::json::parse(r.text).at("bpm").get<double>();
            if (bpm >= kMinBpm && bpm <= kMaxBpm)
            {
                result.bpm = static_cast<std::uint32_t>(bpm);
            }
            else
            {
                result.status = HeartRateStatus::JsonParseOutOfRange;
            }
        }
        catch (const nlohmann::json::parse_error& e)
        {
            result.status = HeartRateStatus::JsonParseError;
        }
        catch (const nlohmann::json::out_of_range& e)
        {
            result.status = HeartRateStatus::JsonParseOutOfRange;
        }
        catch (const nlohmann::json::type_error& e)
        {
            result.status = HeartRateStatus::JsonParseError;
        }
    }
    else
    {
        result.status = HeartRateStatus::RequestFailed;
    }

    return result;
}
