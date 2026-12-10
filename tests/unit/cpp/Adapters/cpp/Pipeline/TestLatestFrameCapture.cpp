#include "Adapters/cpp/TestSupport/FakeProcessor.hpp"
#include "DataProcessor.hpp"
#include "ufeel/Model/Status.hpp"
#include "ufeel/Pipeline/LatestFrameCapture.hpp"

#include <chrono>
#include <gtest/gtest.h>

TEST(
    LatestFrameCaptureTest, CapturesFrames
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::LatestFrameCapture capture;

    EXPECT_EQ(capture.capture(processor), ufeel::Status::Ok);
    EXPECT_EQ(capture.capture(processor), ufeel::Status::Ok);
}

TEST(
    LatestFrameCaptureTest, ReportsUnavailableCameras
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->updateFrameStatus = DataProcessorStatus::FrameUnavailable;
    ufeel::LatestFrameCapture capture;

    EXPECT_EQ(capture.capture(processor), ufeel::Status::InvalidFrame);
}

TEST(
    LatestFrameCaptureTest, DrainsQueuedFramesOnTheFirstCapture
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::LatestFrameCapture capture;

    ASSERT_EQ(capture.capture(processor), ufeel::Status::Ok);

    EXPECT_EQ(backend->updateFrameCalls.load(), 5);
}

TEST(
    LatestFrameCaptureTest, ReadsABlockingCameraOncePerCapture
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->updateFrameDelay = std::chrono::milliseconds(10);
    ufeel::LatestFrameCapture capture;

    for (int i = 0; i < 3; ++i)
    {
        ASSERT_EQ(capture.capture(processor), ufeel::Status::Ok);
    }

    EXPECT_EQ(backend->updateFrameCalls.load(), 3);
}

TEST(
    LatestFrameCaptureTest, StartsOverAfterAFailedRead
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::LatestFrameCapture capture;
    ASSERT_EQ(capture.capture(processor), ufeel::Status::Ok);
    backend->updateFrameStatus = DataProcessorStatus::FrameUnavailable;
    ASSERT_EQ(capture.capture(processor), ufeel::Status::InvalidFrame);
    backend->updateFrameStatus = DataProcessorStatus::Ok;
    backend->updateFrameCalls = 0;

    ASSERT_EQ(capture.capture(processor), ufeel::Status::Ok);

    EXPECT_EQ(backend->updateFrameCalls.load(), 5);
}
