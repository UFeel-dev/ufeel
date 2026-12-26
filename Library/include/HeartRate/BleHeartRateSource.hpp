#ifndef HEARTRATE_BLEHEARTRATESOURCE_HPP
#define HEARTRATE_BLEHEARTRATESOURCE_HPP

#include "HeartRate/HeartRateMeasurement.hpp"
#include "HeartRate/HeartRateSource.hpp"

#include <chrono>
#include <mutex>
#include <optional>
#include <stop_token>
#include <thread>

struct BleTimings
{
    std::chrono::milliseconds poll{200};
    std::chrono::milliseconds retryWait = std::chrono::seconds(5);
    std::chrono::milliseconds maxConnectWait = std::chrono::seconds(30);
    std::chrono::milliseconds silenceLimit = std::chrono::seconds(10);
    std::chrono::milliseconds resolveTime = std::chrono::seconds(10);
    std::chrono::milliseconds resolvePoll{500};
    std::chrono::milliseconds callTimeout = std::chrono::seconds(15);
};

/** Any Bluetooth LE strap or watch with the standard Heart Rate Service, through BlueZ on Linux and
 * WinRT on Windows. */
class BleHeartRateSource final : public HeartRateSource
{
public:

    explicit BleHeartRateSource(BleTimings timings = {});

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

    BleTimings timings_;
    LatestReading latest_;
    mutable std::mutex variabilityMutex_;
    HeartRateVariability variability_;
    std::jthread worker_;
};

#endif // HEARTRATE_BLEHEARTRATESOURCE_HPP
