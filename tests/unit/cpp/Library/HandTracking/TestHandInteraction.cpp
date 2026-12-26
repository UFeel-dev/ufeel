#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandGestureModel.hpp"
#include "HandTracking/HandInteraction.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Library/HandTracking/HandPose.hpp"
#include "opencv2/core/types.hpp"

#include <cstddef>
#include <gtest/gtest.h>

using hand_pose::Pose;
using ufeel::internal::HandFrame;
using ufeel::internal::HandGestureScores;
using ufeel::internal::HandInteraction;
using ufeel::internal::HandPoints;

namespace
{

constexpr float FRAME_SECONDS = 1.0F / 30.0F;
constexpr int FRAME_WIDTH = 640;
constexpr int FRAME_HEIGHT = 480;
constexpr float PALM = 80.0F;

auto openFrame(
    cv::Point2f wrist, Pose pose = Pose::Open
) -> HandFrame
{
    return {
        .image = hand_pose::image(pose, wrist, PALM),
        .world = hand_pose::world(pose),
        .frameSize = cv::Size(FRAME_WIDTH, FRAME_HEIGHT),
        .gestures = {},
        .seconds = FRAME_SECONDS,
    };
}

auto pinchFrame(
    float distance
) -> HandFrame
{
    auto frame = openFrame({320.0F, 400.0F}, Pose::Pinch);
    frame.image.at(ufeel::internal::landmark::THUMB_TIP) =
        frame.image.at(ufeel::internal::landmark::INDEX_TIP) +
        cv::Point3f(distance * PALM, 0.0F, 0.0F);
    return frame;
}

auto gestureScores(
    HandGesture gesture, float score
) -> HandGestureScores
{
    HandGestureScores scores{};
    scores.at(static_cast<std::size_t>(gesture)) = score;
    return scores;
}

} // namespace

TEST(
    HandInteractionTest, PointsWhereTheMirroredPalmIs
)
{
    HandInteraction interaction;
    Hand hand;
    auto const frame = openFrame({300.0F, 380.0F});

    interaction.update(frame, HandPointerArea{}, hand);

    auto const palm = ufeel::internal::palmCenter(frame.image);
    EXPECT_NEAR(hand.pointerX, ((1.0F - (palm.x / 640.0F)) - 0.15F) / 0.7F, 1e-5F);
    EXPECT_NEAR(hand.pointerY, ((palm.y / 480.0F) - 0.1F) / 0.6F, 1e-5F);

    interaction.update(openFrame({20.0F, 380.0F}), HandPointerArea{}, hand);
    EXPECT_FLOAT_EQ(hand.pointerX, 1.0F);
    interaction.update(
        openFrame({300.0F, 380.0F}), {.x = 0.0F, .y = 0.0F, .width = 1.0F, .height = 1.0F}, hand
    );
    EXPECT_NEAR(hand.pointerX, 1.0F - (palm.x / 640.0F), 1e-5F);
}

TEST(
    HandInteractionTest, MeasuresPointerVelocity
)
{
    HandInteraction interaction;
    Hand hand;
    cv::Point2f wrist(400.0F, 380.0F);
    for (int frame = 0; frame < 15; ++frame)
    {
        interaction.update(openFrame(wrist), HandPointerArea{}, hand);
        wrist.x -= 4.48F;
    }

    EXPECT_NEAR(hand.velocityX, 4.48F / 640.0F / 0.7F * 30.0F, 0.01F);
    EXPECT_NEAR(hand.velocityY, 0.0F, 1e-4F);
}

TEST(
    HandInteractionTest, CountsEachPinchOnce
)
{
    HandInteraction interaction;
    Hand hand;

    interaction.update(openFrame({320.0F, 400.0F}), HandPointerArea{}, hand);
    EXPECT_FALSE(hand.pinching);
    EXPECT_FLOAT_EQ(hand.pinchStrength, 0.0F);

    interaction.update(pinchFrame(0.1F), HandPointerArea{}, hand);
    EXPECT_TRUE(hand.pinching);
    EXPECT_EQ(hand.pinchCount, 1U);
    EXPECT_FLOAT_EQ(hand.pinchStrength, 1.0F);

    interaction.update(pinchFrame(0.45F), HandPointerArea{}, hand);
    EXPECT_TRUE(hand.pinching);
    EXPECT_EQ(hand.pinchCount, 1U);
    EXPECT_NEAR(hand.pinchStrength, 0.4F / 0.55F, 1e-4F);

    interaction.update(pinchFrame(0.9F), HandPointerArea{}, hand);
    EXPECT_FALSE(hand.pinching);

    interaction.update(pinchFrame(0.45F), HandPointerArea{}, hand);
    EXPECT_FALSE(hand.pinching);
    interaction.update(pinchFrame(0.1F), HandPointerArea{}, hand);
    EXPECT_EQ(hand.pinchCount, 2U);
}

TEST(
    HandInteractionTest, KeepsAPinchThroughAFlicker
)
{
    HandInteraction interaction;
    Hand hand;
    interaction.update(pinchFrame(0.1F), HandPointerArea{}, hand);

    interaction.update(pinchFrame(0.6F), HandPointerArea{}, hand);
    EXPECT_TRUE(hand.pinching);
    interaction.update(pinchFrame(0.1F), HandPointerArea{}, hand);
    EXPECT_EQ(hand.pinchCount, 1U);

    for (int count = 0; count < 3; ++count)
    {
        interaction.update(pinchFrame(0.6F), HandPointerArea{}, hand);
    }
    EXPECT_FALSE(hand.pinching);
}

TEST(
    HandInteractionTest, SeesASwipeAcrossAGap
)
{
    HandInteraction interaction;
    Hand hand;
    interaction.update(openFrame({450.0F, 380.0F}), HandPointerArea{}, hand);

    auto after = openFrame({200.0F, 380.0F});
    after.seconds = 0.2F;
    interaction.update(after, HandPointerArea{}, hand);

    EXPECT_EQ(hand.lastSwipe, HandSwipe::Right);
    EXPECT_EQ(hand.swipeCount, 1U);
}

TEST(
    HandInteractionTest, IgnoresAPinchWithACurledIndex
)
{
    HandInteraction interaction;
    Hand hand;
    auto frame = openFrame({320.0F, 400.0F}, Pose::Fist);
    frame.image.at(ufeel::internal::landmark::THUMB_TIP) =
        frame.image.at(ufeel::internal::landmark::INDEX_TIP);

    interaction.update(frame, HandPointerArea{}, hand);

    EXPECT_FALSE(hand.pinching);
    EXPECT_EQ(hand.pinchCount, 0U);
}

TEST(
    HandInteractionTest, SeesAQuickSwipeOnce
)
{
    HandInteraction interaction;
    Hand hand;
    cv::Point2f wrist(450.0F, 380.0F);
    for (int frame = 0; frame < 8; ++frame)
    {
        interaction.update(openFrame(wrist), HandPointerArea{}, hand);
        wrist.x -= 35.0F;
    }

    EXPECT_EQ(hand.lastSwipe, HandSwipe::Right);
    EXPECT_EQ(hand.swipeCount, 1U);

    for (int frame = 0; frame < 20; ++frame)
    {
        interaction.update(openFrame(wrist), HandPointerArea{}, hand);
    }
    cv::Point2f up = wrist;
    for (int frame = 0; frame < 8; ++frame)
    {
        interaction.update(openFrame(up), HandPointerArea{}, hand);
        up.y -= 25.0F;
    }
    EXPECT_EQ(hand.lastSwipe, HandSwipe::Up);
    EXPECT_EQ(hand.swipeCount, 2U);
}

TEST(
    HandInteractionTest, IgnoresSlowMovesAndPinchedMoves
)
{
    HandInteraction interaction;
    Hand hand;
    cv::Point2f wrist(450.0F, 380.0F);
    for (int frame = 0; frame < 60; ++frame)
    {
        interaction.update(openFrame(wrist), HandPointerArea{}, hand);
        wrist.x -= 4.0F;
    }
    EXPECT_EQ(hand.swipeCount, 0U);

    for (int frame = 0; frame < 8; ++frame)
    {
        auto pinched = openFrame(wrist, Pose::Pinch);
        interaction.update(pinched, HandPointerArea{}, hand);
        wrist.x += 35.0F;
    }
    EXPECT_TRUE(hand.pinching);
    EXPECT_EQ(hand.swipeCount, 0U);
    EXPECT_EQ(hand.lastSwipe, HandSwipe::None);
}

TEST(
    HandInteractionTest, HoldsAGestureBeforeShowingIt
)
{
    HandInteraction interaction;
    Hand hand;
    auto frame = openFrame({320.0F, 400.0F});
    frame.gestures = gestureScores(HandGesture::OpenPalm, 0.9F);

    interaction.update(frame, HandPointerArea{}, hand);
    EXPECT_EQ(hand.gesture, HandGesture::None);

    for (int count = 0; count < 4; ++count)
    {
        interaction.update(frame, HandPointerArea{}, hand);
    }
    EXPECT_EQ(hand.gesture, HandGesture::OpenPalm);
    EXPECT_FLOAT_EQ(hand.gestureScore, 0.9F);

    frame.gestures = gestureScores(HandGesture::Fist, 0.4F);
    for (int count = 0; count < 5; ++count)
    {
        interaction.update(frame, HandPointerArea{}, hand);
    }
    EXPECT_EQ(hand.gesture, HandGesture::None);
}

TEST(
    HandInteractionTest, ReportsFingersAndTime
)
{
    HandInteraction interaction;
    Hand hand;

    interaction.update(openFrame({320.0F, 400.0F}, Pose::Fist), HandPointerArea{}, hand);
    interaction.update(openFrame({320.0F, 400.0F}, Pose::Fist), HandPointerArea{}, hand);

    EXPECT_EQ(hand.extendedFingers, 0U);
    EXPECT_GT(hand.fingerCurl.at(1), 0.7F);
    EXPECT_NEAR(hand.trackedSeconds, 2.0F * FRAME_SECONDS, 1e-6F);

    auto empty = openFrame({320.0F, 400.0F});
    empty.frameSize = {};
    interaction.update(empty, HandPointerArea{}, hand);
    EXPECT_NEAR(hand.trackedSeconds, 2.0F * FRAME_SECONDS, 1e-6F);
}

TEST(
    HandInteractionTest, TellsHowToPlaceTheHand
)
{
    using ufeel::internal::placementFeedback;

    EXPECT_EQ(
        placementFeedback(
            hand_pose::image(Pose::Open, {320.0F, 400.0F}, PALM),
            cv::Size(FRAME_WIDTH, FRAME_HEIGHT)
        ),
        0U
    );
    EXPECT_EQ(
        placementFeedback(
            hand_pose::image(Pose::Open, {320.0F, 460.0F}, 200.0F),
            cv::Size(FRAME_WIDTH, FRAME_HEIGHT)
        ) & HandFeedbackTooClose,
        HandFeedbackTooClose
    );
    EXPECT_EQ(
        placementFeedback(
            hand_pose::image(Pose::Open, {320.0F, 300.0F}, 20.0F),
            cv::Size(FRAME_WIDTH, FRAME_HEIGHT)
        ),
        HandFeedbackTooFar
    );
    EXPECT_EQ(
        placementFeedback(
            hand_pose::image(Pose::Open, {30.0F, 300.0F}, PALM), cv::Size(FRAME_WIDTH, FRAME_HEIGHT)
        ),
        HandFeedbackRightEdge
    );
    EXPECT_EQ(
        placementFeedback(
            hand_pose::image(Pose::Open, {600.0F, 300.0F}, PALM),
            cv::Size(FRAME_WIDTH, FRAME_HEIGHT)
        ),
        HandFeedbackLeftEdge
    );
    EXPECT_EQ(
        placementFeedback(
            hand_pose::image(Pose::Open, {320.0F, 150.0F}, PALM),
            cv::Size(FRAME_WIDTH, FRAME_HEIGHT)
        ),
        HandFeedbackTopEdge
    );
    EXPECT_EQ(
        placementFeedback(
            hand_pose::image(Pose::Open, {320.0F, 475.0F}, PALM),
            cv::Size(FRAME_WIDTH, FRAME_HEIGHT)
        ),
        HandFeedbackBottomEdge
    );
    EXPECT_EQ(placementFeedback({}, {}), 0U);
}
