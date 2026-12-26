#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Library/HandTracking/HandPose.hpp"

#include <cstdint>
#include <gtest/gtest.h>

using hand_pose::Pose;

namespace
{

constexpr std::uint32_t ALL_FINGERS =
    HandFingerThumb | HandFingerIndex | HandFingerMiddle | HandFingerRing | HandFingerPinky;

} // namespace

TEST(
    HandFingersTest, SeesAnOpenHand
)
{
    auto const state = ufeel::internal::fingerState(hand_pose::world(Pose::Open));

    EXPECT_EQ(state.extended, ALL_FINGERS);
    for (auto const curl : state.curl)
    {
        EXPECT_LT(curl, 0.2F);
    }
}

TEST(
    HandFingersTest, SeesAFist
)
{
    auto const state = ufeel::internal::fingerState(hand_pose::world(Pose::Fist));

    EXPECT_EQ(state.extended, 0U);
    for (auto const curl : state.curl)
    {
        EXPECT_GT(curl, 0.7F);
    }
}

TEST(
    HandFingersTest, MeasuresThePinchInPalmLengths
)
{
    EXPECT_NEAR(
        ufeel::internal::pinchDistance(hand_pose::image(Pose::Pinch, {100.0F, 200.0F}, 50.0F)),
        0.05F,
        1e-4F
    );
    EXPECT_GT(
        ufeel::internal::pinchDistance(hand_pose::image(Pose::Open, {100.0F, 200.0F}, 50.0F)), 1.0F
    );
    EXPECT_FLOAT_EQ(ufeel::internal::pinchDistance({}), 0.0F);
}

TEST(
    HandFingersTest, MeasuresATiltedPalmByItsWidth
)
{
    auto tilted = hand_pose::image(Pose::Open, {100.0F, 200.0F}, 50.0F);
    for (auto& point : tilted)
    {
        point.y = 200.0F + ((point.y - 200.0F) * 0.3F);
    }

    EXPECT_NEAR(ufeel::internal::palmLength(tilted), 15.0F, 1e-3F);
    EXPECT_NEAR(ufeel::internal::handScale(tilted), 50.0F, 5.0F);
}

TEST(
    HandFingersTest, FindsThePalm
)
{
    auto const image = hand_pose::image(Pose::Open, {100.0F, 200.0F}, 50.0F);

    EXPECT_FLOAT_EQ(ufeel::internal::palmLength(image), 50.0F);
    auto const center = ufeel::internal::palmCenter(image);
    EXPECT_NEAR(center.x, 100.0F + (0.43F / 5.0F * 50.0F), 1e-3F);
    EXPECT_NEAR(center.y, 200.0F - (3.75F / 5.0F * 50.0F), 1e-3F);
}
