#include "Utils/CameraReader.hpp"

#include "Utils/CameraList.hpp"
#include "Utils/Log.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/videoio.hpp"

#include <memory>
#include <string>
#include <utility>

namespace
{

class OpenCvCamera final : public CameraDevice
{
public:

    auto open(
        const CameraSettings& settings
    ) -> bool override
    {
#ifdef _WIN32
        const int index = settings.path.empty() ? settings.index : std::stoi(settings.path);
        const bool opened = capture_.open(index, cv::CAP_MSMF);
#else
        const bool opened = settings.path.empty() ? capture_.open(settings.index)
                                                  : capture_.open(settings.path, cv::CAP_V4L2);
#endif
        if (!opened)
        {
            return false;
        }

        if (settings.format == CameraFormat::Mjpg)
        {
            capture_.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
        }
        else if (settings.format == CameraFormat::Yuyv)
        {
            capture_.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('Y', 'U', 'Y', 'V'));
        }
        if (settings.width > 0 && settings.height > 0)
        {
            capture_.set(cv::CAP_PROP_FRAME_WIDTH, settings.width);
            capture_.set(cv::CAP_PROP_FRAME_HEIGHT, settings.height);
        }
        decoded_ = false;
        return true;
    }

    auto grab() -> bool override
    {
        if (!decoded_)
        {
            // ! v4l2 grabs the same frame again until the first one is decoded
            decoded_ = capture_.read(first_);
            return decoded_;
        }
        first_.release();
        return capture_.grab();
    }

    auto retrieve(
        cv::Mat& frame
    ) -> bool override
    {
        if (!first_.empty())
        {
            frame = first_;
            return true;
        }
        return capture_.retrieve(frame);
    }

    void release() override
    {
        capture_.release();
    }

private:

    cv::VideoCapture capture_;
    cv::Mat first_;
    bool decoded_ = false;
};

} // namespace

CameraReader::CameraReader(
    CameraSettings settings, std::unique_ptr<CameraDevice> device, Clock::duration retryInterval
)
    : settings_(std::move(settings))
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

auto CameraReader::grab() -> FrameRead
{
    if (!opened_ && !open())
    {
        return FrameRead::CameraUnavailable;
    }

    if (device_->grab())
    {
        failedReads_ = 0;
        return FrameRead::Frame;
    }

    if (++failedReads_ < kMaxFailedReads)
    {
        return FrameRead::NoFrame;
    }

    logMessage(LogLevel::Warning, "Camera ", name(), " stopped sending frames, reopening it");
    close();
    return FrameRead::CameraUnavailable;
}

auto CameraReader::retrieve(
    cv::Mat& frame
) -> bool
{
    if (opened_ && device_->retrieve(frame) && !frame.empty())
    {
        failedDecodes_ = 0;
        return true;
    }

    frame.release();
    if (opened_ && ++failedDecodes_ >= kMaxFailedReads)
    {
        logMessage(LogLevel::Warning, "Camera ", name(), " sends unreadable frames, reopening it");
        close();
    }
    return false;
}

auto CameraReader::open() -> bool
{
    const auto now = Clock::now();
    if (lastOpenAttempt_ && now - *lastOpenAttempt_ < retryInterval_)
    {
        return false;
    }

    lastOpenAttempt_ = now;
    if (!device_->open(settings_))
    {
        if (!lost_)
        {
            logMessage(LogLevel::Error, "Cannot open camera ", name(), ", retrying");
        }
        lost_ = true;
        return false;
    }

    if (lost_)
    {
        logMessage(LogLevel::Info, "Camera ", name(), " opened");
    }
    opened_ = true;
    lost_ = false;
    failedReads_ = 0;
    failedDecodes_ = 0;
    return true;
}

void CameraReader::select(
    CameraSettings settings
)
{
    if (opened_)
    {
        device_->release();
        opened_ = false;
    }
    settings_ = std::move(settings);
    lost_ = false;
    failedReads_ = 0;
    failedDecodes_ = 0;
    lastOpenAttempt_.reset();
    static_cast<void>(open());
}

auto CameraReader::settings() const -> const CameraSettings&
{
    return settings_;
}

auto CameraReader::name() const -> std::string
{
    return settings_.path.empty() ? std::to_string(settings_.index) : settings_.path;
}

void CameraReader::close()
{
    device_->release();
    opened_ = false;
    lost_ = true;
    failedReads_ = 0;
    lastOpenAttempt_ = Clock::now();
}
