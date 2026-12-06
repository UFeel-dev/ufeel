#ifndef HEARTRATE_BLEHEARTRATESOURCE_HPP
#define HEARTRATE_BLEHEARTRATESOURCE_HPP

#include "HeartRate/HeartRateMeasurement.hpp"
#include "HeartRate/HeartRateSource.hpp"

#include <mutex>
#include <optional>
#include <stop_token>
#include <thread>

/** Any Bluetooth LE strap or watch with the standard Heart Rate Service, through BlueZ on Linux and
 * WinRT on Windows. */
class BleHeartRateSource final : public HeartRateSource
{
public:

    BleHeartRateSource();

    BleHeartRateSource(const BleHeartRateSource&) = delete;
    BleHeartRateSource(BleHeartRateSource&&) = delete;
    auto operator=(const BleHeartRateSource&) -> BleHeartRateSource& = delete;
    auto operator=(BleHeartRateSource&&) -> BleHeartRateSource& = delete;
    ~BleHeartRateSource() override;

    [[nodiscard]] auto read() const -> HeartRateResult override;

    [[nodiscard]] auto variability() const -> std::optional<double> override;

private:

    void run(const std::stop_token& stop);
    void receive(const HeartRateMeasurement& measurement);

    LatestReading latest_;
    mutable std::mutex variabilityMutex_;
    HeartRateVariability variability_;
    std::jthread worker_;
};

#endif // HEARTRATE_BLEHEARTRATESOURCE_HPP
