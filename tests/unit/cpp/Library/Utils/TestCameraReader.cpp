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
    int opens = 0;
    int releases = 0;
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
        int /*index*/
    ) -> bool override
    {
        ++state_->opens;
        return state_->canOpen;
    }

    auto read(
        cv::Mat& frame
    ) -> bool override
    {
        if (!state_->delivers)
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
    return std::make_unique<CameraReader>(0, std::make_unique<FakeCamera>(state), retryInterval);
}

} // namespace

TEST(
    CameraReaderTest, ReadsFramesFromTheOpenedCamera
)
{
    CameraState state;
    auto reader = makeReader(state);
    cv::Mat frame;

    EXPECT_EQ(reader->read(frame), FrameRead::Frame);
    EXPECT_FALSE(frame.empty());
    EXPECT_EQ(state.opens, 1);
}

TEST(
    CameraReaderTest, ReportsACameraThatCannotBeOpenedAndRetriesAfterTheInterval
)
{
    CameraState state{.canOpen = false};
    auto reader = makeReader(state, std::chrono::hours(1));
    cv::Mat frame;

    EXPECT_EQ(reader->read(frame), FrameRead::CameraUnavailable);
    EXPECT_EQ(state.opens, 1);

    auto retrying = makeReader(state);
    state.canOpen = true;
    EXPECT_EQ(retrying->read(frame), FrameRead::Frame);
}

TEST(
    CameraReaderTest, ReopensACameraThatStoppedSendingFrames
)
{
    CameraState state;
    auto reader = makeReader(state);
    cv::Mat frame;
    ASSERT_EQ(reader->read(frame), FrameRead::Frame);

    state.delivers = false;
    for (int read = 1; read < CameraReader::kMaxFailedReads; ++read)
    {
        EXPECT_EQ(reader->read(frame), FrameRead::NoFrame);
    }
    EXPECT_EQ(reader->read(frame), FrameRead::CameraUnavailable);
    EXPECT_EQ(state.releases, 1);

    state.delivers = true;
    EXPECT_EQ(reader->read(frame), FrameRead::Frame);
    EXPECT_EQ(state.opens, 2);
}
