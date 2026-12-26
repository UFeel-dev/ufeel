#include "BodyTracking/BodyTrackingResult.hpp"
#include "DataProcessor.hpp"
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

auto describedBody() -> Body
{
    Body body;
    body.presence = 0.95F;
    body.box = {.x = 0.1F, .y = 0.2F, .width = 0.3F, .height = 0.4F};
    body.landmarks.at(15) = {.x = 0.5F, .y = 0.25F, .z = -0.05F, .visibility = 0.8F};
    body.worldLandmarks.at(16) = {.x = 0.3F, .y = -0.2F, .z = 0.1F, .visibility = 0.7F};
    body.positionX = 0.6F;
    body.positionY = 0.7F;
    body.lean = -12.0F;
    body.leftArm = {.angle = 90.0F, .bend = 10.0F, .visibility = 0.9F};
    body.rightArm = {.angle = 45.0F, .bend = 20.0F, .visibility = 0.6F};
    body.feedback = BodyFeedbackTooClose | BodyFeedbackTopEdge;
    body.trackedSeconds = 4.5F;
    return body;
}

} // namespace

TEST(
    BodyTrackingApiTest, RejectsMissingArguments
)
{
    UFeelBodyTrackingResult result{};
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);
    TestProcessor test;

    EXPECT_EQ(ufeel_update_body_tracking(nullptr), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(
        ufeel_update_body_tracking_from_frame(nullptr, &frame), UFEEL_STATUS_INVALID_PROCESSOR
    );
    EXPECT_EQ(ufeel_get_body_tracking_result(nullptr, &result), UFEEL_STATUS_INVALID_PROCESSOR);
    EXPECT_EQ(
        ufeel_get_body_tracking_result(&test.processor, nullptr), UFEEL_STATUS_INVALID_ARGUMENT
    );
    EXPECT_EQ(
        ufeel_update_body_tracking_from_frame(&test.processor, nullptr), UFEEL_STATUS_INVALID_FRAME
    );
}

TEST(
    BodyTrackingApiTest, MapsUpdateStatuses
)
{
    TestProcessor test;
    std::array<std::uint8_t, 12> pixels{};
    auto frame = makeFrame(pixels);

    EXPECT_EQ(ufeel_update_body_tracking(&test.processor), UFEEL_STATUS_OK);
    EXPECT_EQ(ufeel_update_body_tracking_from_frame(&test.processor, &frame), UFEEL_STATUS_OK);

    test.backend->bodyTracking = {.status = BodyTrackingStatus::BodyUnavailable};
    EXPECT_EQ(ufeel_update_body_tracking(&test.processor), UFEEL_STATUS_NO_BODY_TRACKING);

    test.backend->bodyTrackingStatus = DataProcessorStatus::CameraUnavailable;
    EXPECT_EQ(ufeel_update_body_tracking(&test.processor), UFEEL_STATUS_CAMERA_UNAVAILABLE);

    test.backend->throwOnBodyTracking = true;
    EXPECT_EQ(ufeel_update_body_tracking(&test.processor), UFEEL_STATUS_INTERNAL_ERROR);
}

TEST(
    BodyTrackingApiTest, CopiesEveryBodyField
)
{
    TestProcessor test;
    test.backend->bodyTracking = {.status = BodyTrackingStatus::Valid, .body = describedBody()};
    UFeelBodyTrackingResult result{};

    ASSERT_EQ(ufeel_get_body_tracking_result(&test.processor, &result), UFEEL_STATUS_OK);

    EXPECT_EQ(result.status, UFEEL_BODY_TRACKING_STATUS_VALID);
    auto const& body = result.body;
    EXPECT_FLOAT_EQ(body.presence, 0.95F);
    EXPECT_FLOAT_EQ(body.box.height, 0.4F);
    EXPECT_FLOAT_EQ(body.landmarks[15].y, 0.25F);
    EXPECT_FLOAT_EQ(body.landmarks[15].visibility, 0.8F);
    EXPECT_FLOAT_EQ(body.worldLandmarks[16].z, 0.1F);
    EXPECT_FLOAT_EQ(body.positionX, 0.6F);
    EXPECT_FLOAT_EQ(body.positionY, 0.7F);
    EXPECT_FLOAT_EQ(body.lean, -12.0F);
    EXPECT_FLOAT_EQ(body.leftArm.angle, 90.0F);
    EXPECT_FLOAT_EQ(body.leftArm.bend, 10.0F);
    EXPECT_FLOAT_EQ(body.rightArm.angle, 45.0F);
    EXPECT_FLOAT_EQ(body.rightArm.visibility, 0.6F);
    EXPECT_EQ(body.feedback, UFEEL_BODY_FEEDBACK_TOO_CLOSE | UFEEL_BODY_FEEDBACK_TOP_EDGE);
    EXPECT_FLOAT_EQ(body.trackedSeconds, 4.5F);
}

TEST(
    BodyTrackingApiTest, ReportsAMissingBody
)
{
    TestProcessor test;
    UFeelBodyTrackingResult result{};
    result.body.presence = 1.0F;

    test.backend->bodyTracking = {.status = BodyTrackingStatus::FrameUnavailable};
    EXPECT_EQ(
        ufeel_get_body_tracking_result(&test.processor, &result), UFEEL_STATUS_NO_BODY_TRACKING
    );
    EXPECT_EQ(result.status, UFEEL_BODY_TRACKING_STATUS_FRAME_UNAVAILABLE);
    EXPECT_FLOAT_EQ(result.body.presence, 0.0F);

    test.backend->bodyTracking = {.status = BodyTrackingStatus::BodyUnavailable};
    EXPECT_EQ(
        ufeel_get_body_tracking_result(&test.processor, &result), UFEEL_STATUS_NO_BODY_TRACKING
    );
    EXPECT_EQ(result.status, UFEEL_BODY_TRACKING_STATUS_BODY_UNAVAILABLE);

    test.backend->unsupportedFeatures = BodyTracking;
    EXPECT_EQ(
        ufeel_get_body_tracking_result(&test.processor, &result), UFEEL_STATUS_UNSUPPORTED_FEATURE
    );
    EXPECT_EQ(result.status, UFEEL_BODY_TRACKING_STATUS_UNSUPPORTED_FEATURE);
}

TEST(
    BodyTrackingApiTest, AllocatesAndReleasesResults
)
{
    auto* result = ufeel_create_body_tracking_result();

    ASSERT_NE(result, nullptr);
    EXPECT_EQ(result->status, 0);
    ufeel_free_body_tracking_result(result);
    EXPECT_NO_THROW(ufeel_free_body_tracking_result(nullptr));
}
