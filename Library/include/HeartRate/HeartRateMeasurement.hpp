#ifndef HEARTRATE_HEARTRATEMEASUREMENT_HPP
#define HEARTRATE_HEARTRATEMEASUREMENT_HPP

#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <utility>
#include <vector>

struct HeartRateMeasurement
{
    std::uint32_t bpm = 0;
    std::vector<double> rrIntervals;
};

/** Parses the Heart Rate Measurement characteristic (0x2A37) of the Bluetooth Heart Rate Service.
 * RR intervals are in seconds. */
[[nodiscard]] auto parseHeartRateMeasurement(std::span<const std::uint8_t> value)
    -> std::optional<HeartRateMeasurement>;

/** RMSSD of the RR intervals of the last kWindow, without intervals outside 0.3..2 s or 20 % away
 * from the previous one. */
class HeartRateVariability
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::seconds kWindow{60};
    static constexpr std::size_t kMinimumDifferences = 10;

    void add(double interval, Clock::time_point time = Clock::now());

    [[nodiscard]] auto rmssdMilliseconds(Clock::time_point now = Clock::now()) const
        -> std::optional<double>;

    void clear();

private:

    std::deque<std::pair<Clock::time_point, double>> differences_;
    std::optional<double> previous_;
};

#endif // HEARTRATE_HEARTRATEMEASUREMENT_HPP
