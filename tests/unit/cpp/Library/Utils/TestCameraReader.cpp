#include "Utils/CameraList.hpp"
#include "Utils/CameraReader.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <gtest/gtest.h>
#include <memory>

namespace
{

struct CameraState
{
    bool canOpen = true;
    bool delivers = true;
    bool decodes = true;
    int opens = 0;
    int releases = 0;
    CameraSettings opened;
};

class FakeCamera final : public CameraDevice
{
public:

    explicit FakeCamera(
        CameraState& state
    )
        : state_(&state)
    {
    }

    auto open(
        const CameraSettings& settings
    ) -> bool override
    {
        ++state_->opens;
        state_->opened = settings;
        return state_->canOpen;
    }

    auto grab() -> bool override
    {
        return state_->delivers;
    }

    auto retrieve(
        cv::Mat& frame
    ) -> bool override
    {
        if (!state_->decodes)
        {
            return false;
        }
        frame = cv::Mat(2, 2, CV_8UC3, cv::Scalar::all(1));
        return true;
    }

    void release() override
    {
        ++state_->releases;
    }

private:

    CameraState* state_;
};

auto makeReader(
    CameraState& state, CameraReader::Clock::duration retryInterval = std::chrono::seconds(0)
) -> std::unique_ptr<CameraReader>
{
    return std::make_unique<CameraReader>(
        CameraSettings{}, std::make_unique<FakeCamera>(state), retryInterval
    );
}

} // namespace

TEST(
    CameraReaderTest, ReadsFramesFromTheOpenedCamera
)
{
    CameraState state;
    auto reader = makeReader(state);
    cv::Mat frame;

    EXPECT_EQ(reader->grab(), FrameRead::Frame);
    EXPECT_TRUE(reader->retrieve(frame));
    EXPECT_FALSE(frame.empty());
    EXPECT_EQ(state.opens, 1);
}

TEST(
    CameraReaderTest, ReportsACameraThatCannotBeOpenedAndRetriesAfterTheInterval
)
{
    CameraState state{.canOpen = false};
    auto reader = makeReader(state, std::chrono::hours(1));

    EXPECT_EQ(reader->grab(), FrameRead::CameraUnavailable);
    EXPECT_EQ(state.opens, 1);

    auto retrying = makeReader(state);
    state.canOpen = true;
    EXPECT_EQ(retrying->grab(), FrameRead::Frame);
}

TEST(
    CameraReaderTest, ReopensACameraThatStoppedSendingFrames
)
{
    CameraState state;
    auto reader = makeReader(state);
    ASSERT_EQ(reader->grab(), FrameRead::Frame);

    state.delivers = false;
    for (int read = 1; read < CameraReader::kMaxFailedReads; ++read)
    {
        EXPECT_EQ(reader->grab(), FrameRead::NoFrame);
    }
    EXPECT_EQ(reader->grab(), FrameRead::CameraUnavailable);
    EXPECT_EQ(state.releases, 1);

    state.delivers = true;
    EXPECT_EQ(reader->grab(), FrameRead::Frame);
    EXPECT_EQ(state.opens, 2);
}

TEST(
    CameraReaderTest, SwitchesToTheSelectedCameraAtOnce
)
{
    CameraState state;
    auto reader = makeReader(state, std::chrono::hours(1));
    ASSERT_EQ(reader->grab(), FrameRead::Frame);

    reader->select(
        {.path = "/dev/video2", .width = 1280, .height = 720, .format = CameraFormat::Mjpg}
    );

    EXPECT_EQ(state.releases, 1);
    EXPECT_EQ(state.opens, 2);
    EXPECT_EQ(state.opened.path, "/dev/video2");
    EXPECT_EQ(state.opened.width, 1280);
    EXPECT_EQ(state.opened.format, CameraFormat::Mjpg);
    EXPECT_EQ(reader->grab(), FrameRead::Frame);
}

TEST(
    CameraReaderTest, ReopensACameraThatSendsUnreadableFrames
)
{
    CameraState state{.decodes = false};
    auto reader = makeReader(state);
    cv::Mat frame;
    for (int read = 1; read < CameraReader::kMaxFailedReads; ++read)
    {
        ASSERT_EQ(reader->grab(), FrameRead::Frame);
        EXPECT_FALSE(reader->retrieve(frame));
    }
    EXPECT_EQ(state.releases, 0);
    EXPECT_FALSE(reader->retrieve(frame));
    EXPECT_EQ(state.releases, 1);

    state.decodes = true;
    EXPECT_EQ(reader->grab(), FrameRead::Frame);
    EXPECT_TRUE(reader->retrieve(frame));
    EXPECT_EQ(state.opens, 2);
}
