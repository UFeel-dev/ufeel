#include "Emotions/EmotionResult.hpp"
#include "Emotions/Inference/AffectTracker.hpp"
#include "Emotions/Inference/EmotionTracker.hpp"

#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include <vector>

namespace
{

using Seconds = std::chrono::duration<double>;

constexpr EmotionTrackerSettings kSettings{
    .smoothingSeconds = 0.2,
    .releaseRatio = 0.8,
    .faceTimeoutSeconds = 0.5,
};

constexpr Affect kCalm{.valence = 0.0F, .arousal = 0.0F, .source = AffectSource::Model};
constexpr Affect kScared{.valence = -0.4F, .arousal = 0.8F, .source = AffectSource::Model};

} // namespace

TEST(
    AffectTest, WeighsEachClassByItsProbability
)
{
    const std::vector<Affect> weights{
        {.valence = 0.8F, .arousal = 0.2F},
        {.valence = -0.4F, .arousal = 0.6F},
    };

    const auto affect = affectFromProbabilities({0.75F, 0.25F}, weights);

    EXPECT_FLOAT_EQ(affect.valence, 0.5F);
    EXPECT_FLOAT_EQ(affect.arousal, 0.3F);
    EXPECT_EQ(affect.source, AffectSource::Emotions);
    EXPECT_THROW(
        static_cast<void>(affectFromProbabilities({1.0F}, weights)), std::invalid_argument
    );
}

TEST(
    AffectTest, FollowsHalfOfTheCalibration
)
{
    constexpr Affect kGeneral{.valence = -0.1F, .arousal = 0.0F};
    constexpr Affect kCalibrated{.valence = -0.5F, .arousal = -0.3F};

    const auto affect = withCalibration(kScared, kGeneral, kCalibrated);

    EXPECT_FLOAT_EQ(affect.valence, -0.6F);
    EXPECT_FLOAT_EQ(affect.arousal, 0.65F);
    EXPECT_EQ(affect.source, AffectSource::Model);
}

TEST(
    AffectTrackerTest, SmoothsLikeTheEmotions
)
{
    AffectTracker tracker(kSettings);
    ASSERT_EQ(tracker.update(kCalm, Seconds(0.0)), kCalm);

    const auto affect = tracker.update(kScared, Seconds(0.1));

    const auto weight = static_cast<float>(1.0 - std::exp(-0.1 / kSettings.smoothingSeconds));
    ASSERT_TRUE(affect.has_value());
    EXPECT_NEAR(affect.value().valence, weight * kScared.valence, 1e-6);
    EXPECT_NEAR(affect.value().arousal, weight * kScared.arousal, 1e-6);
}

TEST(
    AffectTrackerTest, KeepsValuesInRange
)
{
    AffectTracker tracker(kSettings);

    const auto affect = tracker.update(Affect{.valence = -1.3F, .arousal = 1.6F}, Seconds(0.0));

    EXPECT_EQ(affect, (Affect{.valence = -1.0F, .arousal = 1.0F}));
}

TEST(
    AffectTrackerTest, ForgetsAfterTheFaceTimeout
)
{
    AffectTracker tracker(kSettings);
    static_cast<void>(tracker.update(kScared, Seconds(0.0)));

    EXPECT_EQ(tracker.update(std::nullopt, Seconds(0.1)), std::nullopt);
    EXPECT_NE(tracker.update(kCalm, Seconds(0.1)), kCalm);
    EXPECT_EQ(tracker.update(std::nullopt, Seconds(0.6)), std::nullopt);
    EXPECT_EQ(tracker.update(kCalm, Seconds(0.1)), kCalm);
}
