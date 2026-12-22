#include "HandTracking/HandSmoother.hpp"
#include "Library/HandTracking/HandPose.hpp"
#include "opencv2/core/types.hpp"

#include <cstddef>
#include <gtest/gtest.h>

using ufeel::internal::HandSmoother;

namespace
{

constexpr float FRAME_SECONDS = 1.0F / 30.0F;

} // namespace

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
