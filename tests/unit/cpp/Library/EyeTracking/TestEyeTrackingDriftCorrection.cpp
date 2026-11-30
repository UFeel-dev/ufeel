#include "EyeTracking/EyeTrackingDriftCorrection.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cstddef>
#include <gtest/gtest.h>
#include <limits>

namespace
{

auto drifted(
    cv::Point2f point
) -> cv::Point2f
{
    return {0.06F + (point.x * 0.9F), point.y - 0.05F};
}

auto remainingError(
    const EyeTrackingDriftCorrection& correction
) -> double
{
    double error = 0.0;
    for (float const x : {0.2F, 0.5F, 0.8F})
    {
        for (float const y : {0.2F, 0.5F, 0.8F})
        {
            cv::Point2f const target(x, y);
            error += cv::norm(correction.apply(drifted(target)) - target);
        }
    }
    return error / 9.0;
}

} // namespace

TEST(
    EyeTrackingDriftCorrectionTest, LeavesEstimatesUnchangedWithoutSamples
)
{
    EyeTrackingDriftCorrection const correction;
    EXPECT_EQ(correction.sampleCount(), 0U);
    EXPECT_EQ(correction.apply({0.3F, 0.7F}), cv::Point2f(0.3F, 0.7F));
}

TEST(
    EyeTrackingDriftCorrectionTest, MovesEstimatesTowardAConfirmedTarget
)
{
    EyeTrackingDriftCorrection correction;
    auto const now = EyeTrackingDriftCorrection::Clock::now();
    correction.addSample({0.6F, 0.45F}, {0.5F, 0.5F}, now);

    auto const corrected = correction.apply({0.6F, 0.45F});
    EXPECT_NEAR(corrected.x, 0.5F, 0.03F);
    EXPECT_NEAR(corrected.y, 0.5F, 0.03F);
    EXPECT_LT(cv::norm(correction.apply({0.2F, 0.8F}) - cv::Point2f(0.12F, 0.84F)), 0.05);
}

TEST(
    EyeTrackingDriftCorrectionTest, LearnsAnAffineDriftFromSpreadTargets
)
{
    EyeTrackingDriftCorrection correction;
    auto now = EyeTrackingDriftCorrection::Clock::now();
    double const before = remainingError(correction);

    for (int round = 0; round < 3; ++round)
    {
        for (float const x : {0.1F, 0.9F})
        {
            for (float const y : {0.1F, 0.9F})
            {
                now += std::chrono::seconds(2);
                correction.addSample(drifted({x, y}), {x, y}, now);
            }
        }
    }

    EXPECT_LT(remainingError(correction), before * 0.25);
}

TEST(
    EyeTrackingDriftCorrectionTest, PrefersRecentSamples
)
{
    EyeTrackingDriftCorrection correction;
    auto now = EyeTrackingDriftCorrection::Clock::now();
    correction.addSample({0.4F, 0.5F}, {0.5F, 0.5F}, now);
    now += std::chrono::minutes(20);
    correction.addSample({0.6F, 0.5F}, {0.5F, 0.5F}, now);

    EXPECT_LT(correction.apply({0.5F, 0.5F}).x, 0.45F);
}

TEST(
    EyeTrackingDriftCorrectionTest, KeepsABoundedHistoryAndResets
)
{
    EyeTrackingDriftCorrection correction;
    auto now = EyeTrackingDriftCorrection::Clock::now();
    float const nan = std::numeric_limits<float>::quiet_NaN();

    correction.addSample({nan, 0.5F}, {0.5F, 0.5F}, now);
    correction.addSample({0.5F, 0.5F}, {0.5F, nan}, now);
    EXPECT_EQ(correction.sampleCount(), 0U);

    for (std::size_t index = 0; index < EyeTrackingDriftCorrection::MAXIMUM_SAMPLES + 5; ++index)
    {
        now += std::chrono::seconds(1);
        correction.addSample({0.9F, 0.9F}, {0.1F, 0.1F}, now);
    }
    EXPECT_EQ(correction.sampleCount(), EyeTrackingDriftCorrection::MAXIMUM_SAMPLES);
    auto const corrected = correction.apply({0.5F, 0.5F});
    EXPECT_GE(corrected.x, 0.5F - 0.36F);

    correction.reset();
    EXPECT_EQ(correction.sampleCount(), 0U);
    EXPECT_EQ(correction.apply({0.9F, 0.9F}), cv::Point2f(0.9F, 0.9F));
}
