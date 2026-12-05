#include "HeartRate/HeartRateMeasurement.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>

namespace
{

constexpr std::uint8_t kSixteenBitValue = 0x01;
constexpr std::uint8_t kEnergyExpended = 0x08;
constexpr std::uint8_t kRrIntervals = 0x10;
constexpr double kRrResolution = 1024.0;
constexpr double kShortestInterval = 0.3;
constexpr double kLongestInterval = 2.0;
constexpr double kLargestChange = 0.2;
constexpr double kMillisecondsPerSecond = 1000.0;

auto byteAt(
    std::span<const std::uint8_t> value, std::size_t offset
) -> std::uint8_t
{
    return *std::next(value.begin(), static_cast<std::ptrdiff_t>(offset));
}

auto readUint16(
    std::span<const std::uint8_t> value, std::size_t offset
) -> std::uint16_t
{
    return static_cast<std::uint16_t>(byteAt(value, offset) | (byteAt(value, offset + 1) << 8U));
}

} // namespace

auto parseHeartRateMeasurement(
    std::span<const std::uint8_t> value
) -> std::optional<HeartRateMeasurement>
{
    if (value.empty())
    {
        return std::nullopt;
    }

    const std::uint8_t flags = byteAt(value, 0);
    std::size_t offset = 1;
    HeartRateMeasurement measurement;
    if ((flags & kSixteenBitValue) != 0U)
    {
        if (value.size() < offset + 2)
        {
            return std::nullopt;
        }
        measurement.bpm = readUint16(value, offset);
        offset += 2;
    }
    else
    {
        if (value.size() < offset + 1)
        {
            return std::nullopt;
        }
        measurement.bpm = byteAt(value, offset);
        offset += 1;
    }

    if ((flags & kEnergyExpended) != 0U)
    {
        offset += 2;
    }

    if ((flags & kRrIntervals) != 0U)
    {
        for (; offset + 1 < value.size(); offset += 2)
        {
            measurement.rrIntervals.push_back(readUint16(value, offset) / kRrResolution);
        }
    }

    return measurement;
}

void HeartRateVariability::add(
    double interval, Clock::time_point time
)
{
    if (interval < kShortestInterval || interval > kLongestInterval)
    {
        previous_.reset();
        return;
    }

    if (previous_ && std::abs(interval - *previous_) <= kLargestChange * *previous_)
    {
        differences_.emplace_back(time, interval - *previous_);
    }
    previous_ = interval;

    while (!differences_.empty() && time - differences_.front().first > kWindow)
    {
        differences_.pop_front();
    }
}

auto HeartRateVariability::rmssdMilliseconds(
    Clock::time_point now
) const -> std::optional<double>
{
    double sum = 0.0;
    std::size_t count = 0;
    for (const auto& [time, difference] : differences_)
    {
        if (now - time <= kWindow)
        {
            sum += difference * difference;
            ++count;
        }
    }

    if (count < kMinimumDifferences)
    {
        return std::nullopt;
    }
    return std::sqrt(sum / static_cast<double>(count)) * kMillisecondsPerSecond;
}

void HeartRateVariability::clear()
{
    differences_.clear();
    previous_.reset();
}
