#include "Emotions/Inference/EmotionTracker.hpp"

#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

using Seconds = std::chrono::duration<double>;

constexpr EmotionTrackerSettings kSettings{
    .smoothingSeconds = 0.2,
    .releaseRatio = 0.8,
    .faceTimeoutSeconds = 0.5,
};

auto makeTracker() -> EmotionTracker
{
    return {{"happy", "neutral"}, {0.6F, 0.6F}, kSettings};
}

auto happyAfter(
    int framesPerSecond
) -> float
{
    auto tracker = makeTracker();
    const Seconds frame(1.0 / framesPerSecond);
    static_cast<void>(tracker.update(std::vector{0.0F, 1.0F}, frame));
    std::map<std::string, float> result;
    for (int index = 0; index < static_cast<int>(0.3 * framesPerSecond); ++index)
    {
        result = tracker.update(std::vector{1.0F, 0.0F}, frame);
    }
    return result.at("happy");
}

} // namespace

TEST(
    EmotionTrackerTest, FirstFrameReportsEmotionsAboveTheirThreshold
)
{
    auto tracker = makeTracker();

    const auto active = tracker.update(std::vector{0.7F, 0.3F}, Seconds(0.0));

    ASSERT_EQ(active.size(), 1U);
    EXPECT_FLOAT_EQ(active.at("happy"), 0.7F);
}

TEST(
    EmotionTrackerTest, SmoothingDoesNotDependOnTheFrameRate
)
{
    const auto expected = static_cast<float>(1.0 - std::exp(-0.3 / kSettings.smoothingSeconds));

    EXPECT_NEAR(happyAfter(30), expected, 1e-5);
    EXPECT_NEAR(happyAfter(120), expected, 1e-5);
}

TEST(
    EmotionTrackerTest, KeepsAnEmotionActiveUntilItFallsBelowTheReleaseThreshold
)
{
    auto tracker = makeTracker();
    static_cast<void>(tracker.update(std::vector{0.9F, 0.1F}, Seconds(0.0)));

    EXPECT_TRUE(tracker.update(std::vector{0.55F, 0.45F}, Seconds(10.0)).contains("happy"));
    EXPECT_FALSE(tracker.update(std::vector{0.4F, 0.6F}, Seconds(10.0)).contains("happy"));
    EXPECT_FALSE(tracker.update(std::vector{0.55F, 0.45F}, Seconds(10.0)).contains("happy"));
}

TEST(
    EmotionTrackerTest, ReportsNothingWithoutAFaceAndResetsAfterTheTimeout
)
{
    auto tracker = makeTracker();
    static_cast<void>(tracker.update(std::vector{1.0F, 0.0F}, Seconds(0.0)));

    EXPECT_TRUE(tracker.update(std::nullopt, Seconds(0.2)).empty());
    const auto resumed = tracker.update(std::vector{0.0F, 1.0F}, Seconds(0.0));
    EXPECT_FLOAT_EQ(resumed.at("happy"), 1.0F);

    EXPECT_TRUE(tracker.update(std::nullopt, Seconds(0.6)).empty());
    const auto restarted = tracker.update(std::vector{0.0F, 1.0F}, Seconds(0.0));
    EXPECT_FALSE(restarted.contains("happy"));
    EXPECT_FLOAT_EQ(restarted.at("neutral"), 1.0F);
}

TEST(
    EmotionTrackerTest, RejectsMismatchedSizes
)
{
    auto tracker = makeTracker();

    EXPECT_THROW(
        static_cast<void>(tracker.update(std::vector{1.0F}, Seconds(0.0))), std::invalid_argument
    );
    EXPECT_THROW(EmotionTracker({"happy"}, {0.5F, 0.5F}, kSettings), std::invalid_argument);
}
