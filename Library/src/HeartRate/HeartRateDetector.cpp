#include "HeartRate/HeartRateDetector.hpp"

#if UFEEL_HAS_BLUEZ
#include "HeartRate/BleHeartRateSource.hpp"
#endif
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/SensorHeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "HeartRate/WatchHeartRateSource.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

HeartRateSensorDetector::HeartRateSensorDetector(
    HeartRateSourceType source, std::uint16_t watchPort, const std::string& sensorUrl
)
{
    if (source == HeartRateSourceType::Auto || source == HeartRateSourceType::Sensor)
    {
        sources_.push_back(std::make_unique<SensorHeartRateSource>(sensorUrl));
    }

    if (source == HeartRateSourceType::Auto || source == HeartRateSourceType::Watch)
    {
        sources_.push_back(std::make_unique<WatchHeartRateSource>(watchPort));
    }

#if UFEEL_HAS_BLUEZ
    if (source == HeartRateSourceType::Auto || source == HeartRateSourceType::Bluetooth)
    {
        sources_.push_back(std::make_unique<BleHeartRateSource>());
    }
#endif
}

HeartRateSensorDetector::HeartRateSensorDetector(
    std::vector<std::unique_ptr<HeartRateSource>> sources
)
    : sources_(std::move(sources))
{
}

void HeartRateSensorDetector::setPairingCode(
    std::string_view code
)
{
    for (const auto& source : sources_)
    {
        source->setPairingCode(code);
    }
}

auto HeartRateSensorDetector::variability() const -> std::optional<double>
{
    for (const auto& source : sources_)
    {
        if (source->read().status != HeartRateStatus::Valid)
        {
            continue;
        }
        return source->variability();
    }
    return std::nullopt;
}

auto HeartRateSensorDetector::process() const -> HeartRateResult
{
    if (sources_.size() == 1)
    {
        return sources_.front()->read();
    }

    for (const auto& source : sources_)
    {
        HeartRateResult const result = source->read();

        if (result.status == HeartRateStatus::Valid)
        {
            return result;
        }
    }

    return {
        .bpm = 0,
        .status = HeartRateStatus::NoData,
    };
}
