#include "Utils/CameraReader.hpp"

#include "Utils/Log.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/videoio.hpp"

#include <memory>
#include <utility>

namespace
{

class OpenCvCamera final : public CameraDevice
{
public:

    auto open(
        int index
    ) -> bool override
    {
        return capture_.open(index);
    }

    auto read(
        cv::Mat& frame
    ) -> bool override
    {
        return capture_.read(frame);
    }

    void release() override
    {
        capture_.release();
    }

private:

    cv::VideoCapture capture_;
};

} // namespace

CameraReader::CameraReader(
    int index, std::unique_ptr<CameraDevice> device, Clock::duration retryInterval
)
    : index_(index)
    , device_(device ? std::move(device) : std::make_unique<OpenCvCamera>())
    , retryInterval_(retryInterval)
{
    static_cast<void>(open());
}

CameraReader::~CameraReader()
{
    if (opened_)
    {
        device_->release();
    }
}

auto CameraReader::read(
    cv::Mat& frame
) -> FrameRead
{
    if (!opened_ && !open())
    {
        return FrameRead::CameraUnavailable;
    }

    if (device_->read(frame) && !frame.empty())
    {
        failedReads_ = 0;
        return FrameRead::Frame;
    }

    if (++failedReads_ < kMaxFailedReads)
    {
        return FrameRead::NoFrame;
    }

    logMessage(LogLevel::Warning, "Camera ", index_, " stopped sending frames, reopening it");
    close();
    return FrameRead::CameraUnavailable;
}

auto CameraReader::open() -> bool
{
    const auto now = Clock::now();
    if (lastOpenAttempt_ && now - *lastOpenAttempt_ < retryInterval_)
    {
        return false;
    }

    lastOpenAttempt_ = now;
    if (!device_->open(index_))
    {
        if (!lost_)
        {
            logMessage(LogLevel::Error, "Cannot open camera ", index_, ", retrying");
        }
        lost_ = true;
        return false;
    }

    if (lost_)
    {
        logMessage(LogLevel::Info, "Camera ", index_, " opened");
    }
    opened_ = true;
    lost_ = false;
    failedReads_ = 0;
    return true;
}

void CameraReader::close()
{
    device_->release();
    opened_ = false;
    lost_ = true;
    failedReads_ = 0;
    lastOpenAttempt_ = Clock::now();
}
