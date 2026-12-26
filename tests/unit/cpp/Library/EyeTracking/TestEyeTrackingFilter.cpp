#include "EyeTracking/EyeTrackingFilter.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <limits>

namespace
{

constexpr auto FRAME = std::chrono::milliseconds(33);

} // namespace

TEST(
    EyeTrackingFilterTest, StartsAndRestartsOnTheMeasurement
)
{
    EyeTrackingFilter filter;
    auto now = EyeTrackingFilter::Clock::now();

    EXPECT_EQ(filter.update({0.2F, 0.3F}, 1.0, now), cv::Point2f(0.2F, 0.3F));
    EXPECT_NE(filter.update({0.8F, 0.3F}, 1.0, now + FRAME), cv::Point2f(0.8F, 0.3F));
    now += std::chrono::seconds(1);
    EXPECT_EQ(filter.update({0.6F, 0.7F}, 1.0, now), cv::Point2f(0.6F, 0.7F));

    filter.reset();
    EXPECT_EQ(filter.update({0.1F, 0.9F}, 1.0, now + FRAME), cv::Point2f(0.1F, 0.9F));
}

TEST(
    EyeTrackingFilterTest, SmoothsFixationNoise
)
{
    EyeTrackingFilter filter;
    auto noise = [](int frame, double phase) -> float {
        return static_cast<float>(0.04 * std::sin((frame * 2.39996) + phase));
    };
    auto now = EyeTrackingFilter::Clock::now();
    double rawSpread = 0.0;
    double filteredSpread = 0.0;
    for (int frame = 0; frame < 300; ++frame)
    {
        now += FRAME;
        cv::Point2f const raw(0.5F + noise(frame, 0.0), 0.5F + noise(frame * 3, 1.0));
        auto const filtered = filter.update(raw, 1.0, now);
        if (frame >= 30)
        {
            rawSpread += cv::norm(raw - cv::Point2f(0.5F, 0.5F));
            filteredSpread += cv::norm(filtered - cv::Point2f(0.5F, 0.5F));
        }
    }
    EXPECT_LT(filteredSpread, rawSpread * 0.5);
}

TEST(
    EyeTrackingFilterTest, FollowsSaccadesQuickly
)
{
    EyeTrackingFilter filter;
    auto now = EyeTrackingFilter::Clock::now();
    for (int frame = 0; frame < 30; ++frame)
    {
        now += FRAME;
        static_cast<void>(filter.update({0.2F, 0.5F}, 1.0, now));
    }
    cv::Point2f position;
    for (int frame = 0; frame < 6; ++frame)
    {
        now += FRAME;
        position = filter.update({0.8F, 0.5F}, 1.0, now);
    }
    EXPECT_GT(position.x, 0.74F);
}

TEST(
    EyeTrackingFilterTest, IgnoresASingleOutlier
)
{
    EyeTrackingFilter filter;
    auto now = EyeTrackingFilter::Clock::now();
    for (int frame = 0; frame < 10; ++frame)
    {
        now += FRAME;
        static_cast<void>(filter.update({0.3F, 0.5F}, 1.0, now));
    }
    EXPECT_FLOAT_EQ(filter.update({0.9F, 0.5F}, 1.0, now + FRAME).x, 0.3F);
    EXPECT_FLOAT_EQ(filter.update({0.3F, 0.5F}, 1.0, now + (FRAME * 2)).x, 0.3F);

    EXPECT_FLOAT_EQ(filter.update({0.9F, 0.5F}, 1.0, now + (FRAME * 3)).x, 0.3F);
    EXPECT_FLOAT_EQ(filter.update({0.0F, 0.5F}, 1.0, now + (FRAME * 4)).x, 0.3F);
}

TEST(
    EyeTrackingFilterTest, KeepsTheLastFixationAfterACameraHiccup
)
{
    EyeTrackingFilter filter;
    auto const now = EyeTrackingFilter::Clock::now();
    static_cast<void>(filter.update({0.5F, 0.5F}, 1.0, now));
    static_cast<void>(filter.update({0.9F, 0.5F}, 1.0, now + std::chrono::milliseconds(450)));
    EXPECT_FLOAT_EQ(filter.update({0.1F, 0.5F}, 1.0, now + std::chrono::milliseconds(480)).x, 0.5F);
}

TEST(
    EyeTrackingFilterTest, StaysCloseToASlowlyMovingGaze
)
{
    EyeTrackingFilter filter;
    auto now = EyeTrackingFilter::Clock::now();
    for (int frame = 0; frame < 90; ++frame)
    {
        now += FRAME;
        auto const x = 0.1F + (0.008F * static_cast<float>(frame));
        EXPECT_NEAR(filter.update({x, 0.5F}, 1.0, now).x, x, 0.07F);
    }
}

TEST(
    EyeTrackingFilterTest, WeighsMeasurementsByQuality
)
{
    auto respond = [](double quality) -> float {
        EyeTrackingFilter filter;
        auto now = EyeTrackingFilter::Clock::now();
        static_cast<void>(filter.update({0.5F, 0.5F}, 1.0, now));
        return filter.update({0.52F, 0.5F}, quality, now + FRAME).x;
    };
    EXPECT_LT(respond(0.0), respond(1.0));
}

TEST(
    EyeTrackingFilterTest, IgnoresInvalidMeasurements
)
{
    EyeTrackingFilter filter;
    auto const now = EyeTrackingFilter::Clock::now();
    float const nan = std::numeric_limits<float>::quiet_NaN();

    EXPECT_EQ(filter.update({nan, 0.5F}, 1.0, now), cv::Point2f());
    static_cast<void>(filter.update({0.4F, 0.6F}, 1.0, now));
    EXPECT_EQ(filter.update({0.5F, nan}, 1.0, now + FRAME), cv::Point2f(0.4F, 0.6F));

    filter.reset();
    static_cast<void>(filter.update({1.0F, 0.0F}, 1.0, now));
    EXPECT_EQ(filter.update({1.0F, 0.0F}, std::nan(""), now + FRAME), cv::Point2f(1.0F, 0.0F));
}
