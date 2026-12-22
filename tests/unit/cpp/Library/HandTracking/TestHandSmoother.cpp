#include "HandTracking/HandSmoother.hpp"
#include "Library/HandTracking/HandPose.hpp"
#include "opencv2/core/types.hpp"

#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>

using ufeel::internal::HandSmoother;
using ufeel::internal::OneEuroFilter;

namespace
{

constexpr float FRAME_SECONDS = 1.0F / 30.0F;

} // namespace

TEST(
    OneEuroFilterTest, StartsOnTheFirstValue
)
{
    OneEuroFilter filter(1.0F, 0.0F, 1.0F);

    EXPECT_FLOAT_EQ(filter.filter(3.0F, FRAME_SECONDS), 3.0F);
    EXPECT_FLOAT_EQ(filter.filter(9.0F, 0.0F), 3.0F);

    filter.reset();
    EXPECT_FLOAT_EQ(filter.filter(5.0F, FRAME_SECONDS), 5.0F);
}

TEST(
    OneEuroFilterTest, SmoothsJitterAtRest
)
{
    OneEuroFilter filter(0.05F, 80.0F, 1.0F);
    float rawSpread = 0.0F;
    float filteredSpread = 0.0F;
    filter.filter(0.0F, FRAME_SECONDS, 1.0F / 160.0F);
    for (int frame = 1; frame < 120; ++frame)
    {
        float const raw = std::sin(static_cast<float>(frame) * 2.4F) * 0.5F;
        float const filtered = filter.filter(raw, FRAME_SECONDS, 1.0F / 160.0F);
        rawSpread += std::abs(raw);
        filteredSpread += std::abs(filtered);
    }

    EXPECT_LT(filteredSpread, rawSpread * 0.5F);
}

TEST(
    OneEuroFilterTest, FollowsFastMotion
)
{
    OneEuroFilter filter(0.05F, 80.0F, 1.0F);
    float value = 0.0F;
    filter.filter(value, FRAME_SECONDS, 0.01F);
    float filtered = 0.0F;
    for (int frame = 0; frame < 10; ++frame)
    {
        value += 20.0F;
        filtered = filter.filter(value, FRAME_SECONDS, 0.01F);
    }

    EXPECT_GT(filtered, value - 40.0F);
}

TEST(
    HandSmootherTest, KeepsAStillHandInPlace
)
{
    HandSmoother smoother;
    auto image = hand_pose::image(hand_pose::Pose::Open, {320.0F, 400.0F}, 80.0F);
    auto world = hand_pose::world(hand_pose::Pose::Open);
    auto const expectedImage = image;
    auto const expectedWorld = world;

    for (int frame = 0; frame < 5; ++frame)
    {
        smoother.smooth(image, world, 160.0F, FRAME_SECONDS);
    }

    for (std::size_t index = 0; index < image.size(); ++index)
    {
        EXPECT_NEAR(image.at(index).x, expectedImage.at(index).x, 1e-3F);
        EXPECT_NEAR(world.at(index).y, expectedWorld.at(index).y, 1e-6F);
    }
}

TEST(
    HandSmootherTest, DampsAOneFrameJump
)
{
    HandSmoother smoother;
    auto image = hand_pose::image(hand_pose::Pose::Open, {320.0F, 400.0F}, 80.0F);
    auto world = hand_pose::world(hand_pose::Pose::Open);
    smoother.smooth(image, world, 160.0F, FRAME_SECONDS);

    auto jumped = hand_pose::image(hand_pose::Pose::Open, {324.0F, 400.0F}, 80.0F);
    smoother.smooth(jumped, world, 160.0F, FRAME_SECONDS);

    EXPECT_GT(jumped.front().x, 320.0F);
    EXPECT_LT(jumped.front().x, 323.5F);

    smoother.reset();
    auto restarted = hand_pose::image(hand_pose::Pose::Open, {500.0F, 400.0F}, 80.0F);
    smoother.smooth(restarted, world, 160.0F, FRAME_SECONDS);
    EXPECT_FLOAT_EQ(restarted.front().x, 500.0F);
}
