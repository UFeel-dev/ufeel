#include "DataProcessor.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Wrapper/support/ProcessorBackendFake.hpp"
#include "ufeel.h"

#include <array>
#include <cstdint>
#include <gtest/gtest.h>
#include <memory>
#include <utility>

namespace
{

struct TestProcessor
{
    std::unique_ptr<ProcessorBackendFake> ownedBackend = std::make_unique<ProcessorBackendFake>();
    ProcessorBackendFake* backend = ownedBackend.get();
    UFeelProcessor processor{std::move(ownedBackend)};
};

auto makeFrame(
    std::array<std::uint8_t, 12>& pixels
) -> UFeelFrame
{
    return {
        .data = pixels.data(),
        .width = 2,
        .height = 2,
        .channels = 3,
        .stride = 6,
        .dataSize = pixels.size(),
    };
}

auto describedHand() -> Hand
{
    Hand hand;
    hand.id = 4;
    hand.handedness = Handedness::Left;
    hand.handednessScore = 0.8F;
    hand.presence = 0.95F;
    hand.box = {.x = 0.1F, .y = 0.2F, .width = 0.3F, .height = 0.4F};
    hand.landmarks.at(8) = {.x = 0.5F, .y = 0.25F, .z = -0.05F};
    hand.worldLandmarks.at(4) = {.x = 0.01F, .y = -0.02F, .z = 0.03F};
    hand.pointerX = 0.6F;
    hand.pointerY = 0.7F;
    hand.velocityX = -1.5F;
    hand.velocityY = 0.5F;
    hand.gesture = HandGesture::ThumbUp;
    hand.gestureScore = 0.75F;
    hand.extendedFingers = HandFingerThumb | HandFingerIndex;
    hand.fingerCurl = {0.1F, 0.2F, 0.9F, 0.9F, 0.8F};
    hand.pinchStrength = 0.65F;
    hand.pinching = true;
    hand.pinchCount = 3;
    hand.lastSwipe = HandSwipe::Down;
    hand.swipeCount = 2;
    hand.feedback = HandFeedbackTooFar | HandFeedbackTopEdge;
    hand.trackedSeconds = 4.5F;
    return hand;
}

} // namespace

TEST(
    HandTrackingApiTest, RejectsMissingArguments
)
{
    UFeelHandTrackingResult result{};
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);
    TestProcessor test;

    EXPECT_EQ(ufeel_update_hand_tracking(nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(
        ufeel_update_hand_tracking_from_frame(nullptr, &frame), UFEEL_STATUS_INVALID_PROCESSOR
    );
    EXPECT_EQ(ufeel_get_hand_tracking_result(nullptr, &result), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(ufeel_set_hand_tracking_max_hands(nullptr, 1), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(
        ufeel_set_hand_tracking_pointer_area(nullptr, {0.0F, 0.0F, 1.0F, 1.0F}),
        UFEEL_STATUS_INVALID_PROCESSOR
    );
    EXPECT_EQ(
        ufeel_get_hand_tracking_result(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(
        ufeel_update_hand_tracking_from_frame(&test.processor, nullptr), UFEEL_STATUS_INVALID_FRAME
    );
    EXPECT_EQ(ufeel_set_hand_tracking_max_hands(&test.processor, 0), UFEEL_STATUS_INVALID_ARGUMENT);
    EXPECT_EQ(ufeel_set_hand_tracking_max_hands(&test.processor, 3), UFEEL_STATUS_INVALID_ARGUMENT);
}

TEST(
    HandTrackingApiTest, MapsUpdateStatuses
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);

    EXPECT_EQ(ufeel_update_hand_tracking(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_update_hand_tracking_from_frame(&test.processor, &frame), UFEEL_STATUS_OK);

    test.backend->handTracking = {.status = HandTrackingStatus::HandUnavailable};
    EXPECT_EQ(ufeel_update_hand_tracking(&test.processor), UFEEL_STATUS_NO_HAND_TRACKING);

    test.backend->handTrackingStatus = DataProcessorStatus::CameraUnavailable;
    EXPECT_EQ(ufeel_update_hand_tracking(&test.processor), UFEEL_STATUS_CAMERA_UNAVAILABLE);

    test.backend->throwOnHandTracking = true;
    EXPECT_EQ(ufeel_update_hand_tracking(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
}

TEST(
    HandTrackingApiTest, CopiesEveryHandField
)
{
    TestProcessor test;
    test.backend->handTracking = {.status = HandTrackingStatus::Valid, .hands = {describedHand()}};
    UFeelHandTrackingResult result{};

    ASSERT_EQ(ufeel_get_hand_tracking_result(&test.processor, &result), UFEEL_STATUS_OK);

    EXPECT_EQ(result.status, UFEEL_HAND_TRACKING_STATUS_VALID);
    ASSERT_EQ(result.count, 1);
    auto const& hand = result.hands[0];
    EXPECT_EQ(hand.id, 4);
    EXPECT_EQ(hand.handedness, UFEEL_HANDEDNESS_LEFT);
    EXPECT_FLOAT_EQ(hand.handednessScore, 0.8F);
    EXPECT_FLOAT_EQ(hand.presence, 0.95F);
    EXPECT_FLOAT_EQ(hand.box.height, 0.4F);
    EXPECT_FLOAT_EQ(hand.landmarks[8].y, 0.25F);
    EXPECT_FLOAT_EQ(hand.landmarks[8].z, -0.05F);
    EXPECT_FLOAT_EQ(hand.worldLandmarks[4].z, 0.03F);
    EXPECT_FLOAT_EQ(hand.pointerX, 0.6F);
    EXPECT_FLOAT_EQ(hand.pointerY, 0.7F);
    EXPECT_FLOAT_EQ(hand.velocityX, -1.5F);
    EXPECT_FLOAT_EQ(hand.velocityY, 0.5F);
    EXPECT_EQ(hand.gesture, UFEEL_HAND_GESTURE_THUMB_UP);
    EXPECT_FLOAT_EQ(hand.gestureScore, 0.75F);
    EXPECT_EQ(hand.extendedFingers, UFEEL_FINGER_THUMB | UFEEL_FINGER_INDEX);
    EXPECT_FLOAT_EQ(hand.fingerCurl[2], 0.9F);
    EXPECT_FLOAT_EQ(hand.pinchStrength, 0.65F);
    EXPECT_EQ(hand.isPinching, 1);
    EXPECT_EQ(hand.pinchCount, 3U);
    EXPECT_EQ(hand.lastSwipe, UFEEL_HAND_SWIPE_DOWN);
    EXPECT_EQ(hand.swipeCount, 2U);
    EXPECT_EQ(hand.feedback, UFEEL_HAND_FEEDBACK_TOO_FAR | UFEEL_HAND_FEEDBACK_TOP_EDGE);
    EXPECT_FLOAT_EQ(hand.trackedSeconds, 4.5F);
}

TEST(
    HandTrackingApiTest, KeepsAtMostTwoHands
)
{
    TestProcessor test;
    test.backend->handTracking = {
        .status = HandTrackingStatus::Valid,
        .hands = {Hand{.id = 1}, Hand{.id = 2}, Hand{.id = 3}}};
    UFeelHandTrackingResult result{};

    EXPECT_EQ(ufeel_get_hand_tracking_result(&test.processor, &result), UFEEL_STATUS_OK);
    EXPECT_EQ(result.count, UFEEL_HAND_MAX_COUNT);
    EXPECT_EQ(result.hands[1].id, 2);
}

TEST(
    HandTrackingApiTest, ReportsMissingHands
)
{
    TestProcessor test;
    UFeelHandTrackingResult result{};
    result.count = 2;

    test.backend->handTracking = {.status = HandTrackingStatus::FrameUnavailable};
    EXPECT_EQ(
        ufeel_get_hand_tracking_result(&test.processor, &result), UFEEL_STATUS_NO_HAND_TRACKING
    );
    EXPECT_EQ(result.status, UFEEL_HAND_TRACKING_STATUS_FRAME_UNAVAILABLE);
    EXPECT_EQ(result.count, 0);

    test.backend->handTracking = {.status = HandTrackingStatus::HandUnavailable};
    EXPECT_EQ(
        ufeel_get_hand_tracking_result(&test.processor, &result), UFEEL_STATUS_NO_HAND_TRACKING
    );
    EXPECT_EQ(result.status, UFEEL_HAND_TRACKING_STATUS_HAND_UNAVAILABLE);

    test.backend->unsupportedFeatures = HandTracking;
    EXPECT_EQ(
        ufeel_get_hand_tracking_result(&test.processor, &result), UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
    EXPECT_EQ(result.status, UFEEL_HAND_TRACKING_STATUS_UNSUPPORTED_FEATURE);
    EXPECT_EQ(
        ufeel_set_hand_tracking_max_hands(&test.processor, 1), UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
}

TEST(
    HandTrackingApiTest, ForwardsSettings
)
{
    TestProcessor test;

    EXPECT_EQ(ufeel_set_hand_tracking_max_hands(&test.processor, 1), UFEEL_STATUS_OK);
    EXPECT_EQ(test.backend->handTrackingMaxHands, 1);
    EXPECT_EQ(
        ufeel_set_hand_tracking_pointer_area(&test.processor, {0.1F, 0.2F, 0.5F, 0.6F}),
        UFEEL_STATUS_OK
    );
    EXPECT_FLOAT_EQ(test.backend->handTrackingPointerArea.y, 0.2F);
    EXPECT_FLOAT_EQ(test.backend->handTrackingPointerArea.height, 0.6F);

    test.backend->handTrackingStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_EQ(
        ufeel_set_hand_tracking_pointer_area(&test.processor, {0.5F, 0.5F, 0.6F, 0.6F}),
        UFEEL_STATUS_INVALID_ARGUMENT
    );
}

TEST(
    HandTrackingApiTest, AllocatesAndReleasesResults
)
{
    auto* result = ufeel_create_hand_tracking_result();

    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->count, 0);
    EXPECT_EQ(result->status, 0);
    ufeel_free_hand_tracking_result(result);
    EXPECT_NO_THROW(ufeel_free_hand_tracking_result(nullptr));
}
