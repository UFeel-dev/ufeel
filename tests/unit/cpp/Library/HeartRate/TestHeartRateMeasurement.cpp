#include "HeartRate/HeartRateMeasurement.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <gtest/gtest.h>

TEST(
    HeartRateMeasurementTest, ReadsAnEightBitHeartRate
)
{
    constexpr std::array<std::uint8_t, 2> value{0x00, 72};

    const auto measurement = parseHeartRateMeasurement(value).value_or(HeartRateMeasurement{});

    EXPECT_EQ(measurement.bpm, 72U);
    EXPECT_TRUE(measurement.rrIntervals.empty());
}

TEST(
    HeartRateMeasurementTest, ReadsASixteenBitHeartRateEnergyAndRrIntervals
)
{
    constexpr std::array<std::uint8_t, 9> value{
        0x19, 0x2C, 0x01, 0x10, 0x00, 0x00, 0x04, 0x00, 0x02};

    const auto measurement = parseHeartRateMeasurement(value).value_or(HeartRateMeasurement{});

    EXPECT_EQ(measurement.bpm, 300U);
    ASSERT_EQ(measurement.rrIntervals.size(), 2U);
    EXPECT_DOUBLE_EQ(measurement.rrIntervals.at(0), 1.0);
    EXPECT_DOUBLE_EQ(measurement.rrIntervals.at(1), 0.5);
}

TEST(
    HeartRateMeasurementTest, RejectsTruncatedValues
)
{
    constexpr std::array<std::uint8_t, 2> sixteenBit{0x01, 0x2C};

    EXPECT_FALSE(parseHeartRateMeasurement({}).has_value());
    EXPECT_FALSE(parseHeartRateMeasurement(sixteenBit).has_value());
}

TEST(
    HeartRateVariabilityTest, ComputesTheRmssdOfRecentIntervals
)
{
    HeartRateVariability variability;
    const auto start = HeartRateVariability::Clock::time_point();
    for (int beat = 0; beat <= 20; ++beat)
    {
        variability.add(beat % 2 == 0 ? 0.80 : 0.84, start + std::chrono::seconds(beat));
    }

    const auto rmssd = variability.rmssdMilliseconds(start + std::chrono::seconds(20));

    EXPECT_NEAR(rmssd.value_or(-1.0), 40.0, 1e-6);
    EXPECT_FALSE(variability.rmssdMilliseconds(start + std::chrono::minutes(5)).has_value());
}

TEST(
    HeartRateVariabilityTest, IgnoresArtifacts
)
{
    HeartRateVariability variability;
    const auto start = HeartRateVariability::Clock::time_point();
    for (int beat = 0; beat <= 20; ++beat)
    {
        variability.add(0.8, start + std::chrono::seconds(beat));
        variability.add(beat == 10 ? 3.0 : 0.8, start + std::chrono::seconds(beat));
        variability.add(beat == 12 ? 0.4 : 0.8, start + std::chrono::seconds(beat));
    }

    const auto rmssd = variability.rmssdMilliseconds(start + std::chrono::seconds(20));

    EXPECT_NEAR(rmssd.value_or(-1.0), 0.0, 1e-9);
}

TEST(
    HeartRateVariabilityTest, NeedsEnoughIntervals
)
{
    HeartRateVariability variability;
    variability.add(0.8);
    variability.add(0.82);

    EXPECT_FALSE(variability.rmssdMilliseconds().has_value());
}
