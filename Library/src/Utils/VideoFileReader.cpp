#include "Utils/VideoFileReader.hpp"

#include "Utils/Utf8Path.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/imgcodecs.hpp"
#include "opencv2/videoio.hpp"
#include "opencv2/videoio/registry.hpp"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>

namespace
{

constexpr double kFallbackFramesPerSecond = 30.0;
constexpr double kMinimumFramesPerSecond = 1.0;
constexpr std::chrono::seconds kMaximumDelay{1};

auto open(
    cv::VideoCapture& capture, const std::string& utf8Path
) -> bool
{
    const auto file = pathFromUtf8(utf8Path);
    const std::string path = narrowPath(file);
    std::error_code error;
    const bool isPattern = utf8Path.contains('%') && !std::filesystem::is_regular_file(file, error);
    if (isPattern || cv::haveImageReader(path))
    {
        return capture.open(path, cv::CAP_IMAGES);
    }
    if (capture.open(path, cv::CAP_OPENCV_MJPEG))
    {
        return true;
    }
    for (const cv::VideoCaptureAPIs backend : cv::videoio_registry::getStreamBackends())
    {
        if (backend != cv::CAP_IMAGES && backend != cv::CAP_OPENCV_MJPEG &&
            capture.open(path, backend))
        {
            return true;
        }
    }
    return false;
}

} // namespace

VideoFileReader::VideoFileReader(
    const std::string& path, bool loop
)
    : loop_(loop)
{
    if (path.empty() || !open(capture_, path))
    {
        throw std::runtime_error(
            "Cannot open the video file '" + path +
            "': use an MJPEG .avi video or an image sequence (frame_000.png, frame_001.png...)"
        );
    }

    bool const isImageSequence =
        static_cast<int>(capture_.get(cv::CAP_PROP_BACKEND)) == cv::CAP_IMAGES;
    double framesPerSecond = capture_.get(cv::CAP_PROP_FPS);
    // ! opencv reports 1 frame per second for every image sequence
    if (isImageSequence || !std::isfinite(framesPerSecond) ||
        framesPerSecond < kMinimumFramesPerSecond)
    {
        framesPerSecond = kFallbackFramesPerSecond;
    }
    period_ = std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(1.0 / framesPerSecond)
    );
    if (isImageSequence)
    {
        imageCount_ = static_cast<std::int64_t>(capture_.get(cv::CAP_PROP_FRAME_COUNT));
    }
    restartClock();
}

auto VideoFileReader::grab() -> bool
{
    const auto due = start_ + (frameIndex_ * period_);
    const auto now = Clock::now();
    if (now < due)
    {
        std::this_thread::sleep_until(due);
    }
    else if (now - due > kMaximumDelay)
    {
        start_ = now - (frameIndex_ * period_);
    }

    const bool pastLastImage = imageCount_ > 0 && frameIndex_ >= imageCount_;
    if (!pastLastImage && capture_.grab())
    {
        ++frameIndex_;
        return true;
    }

    if (!loop_ || !capture_.set(cv::CAP_PROP_POS_FRAMES, 0.0) || !capture_.grab())
    {
        return false;
    }

    restartClock();
    ++frameIndex_;
    return true;
}

auto VideoFileReader::framePeriod() const -> Clock::duration
{
    return period_;
}

auto VideoFileReader::retrieve(
    cv::Mat& frame
) -> bool
{
    return capture_.retrieve(frame) && !frame.empty();
}

void VideoFileReader::restartClock()
{
    start_ = Clock::now();
    frameIndex_ = 0;
}
