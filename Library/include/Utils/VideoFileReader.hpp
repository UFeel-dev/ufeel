#ifndef UTILS_VIDEOFILEREADER_HPP
#define UTILS_VIDEOFILEREADER_HPP

#include "opencv2/core/mat.hpp"
#include "opencv2/videoio.hpp"

#include <chrono>
#include <cstdint>
#include <string>

/** Reads a video file at its frame rate: a read waits until the next frame is due, like a camera.
 */
class VideoFileReader
{
public:

    using Clock = std::chrono::steady_clock;

    /** Throws std::runtime_error when the file cannot be opened. */
    VideoFileReader(const std::string& path, bool loop);

    [[nodiscard]] auto read(cv::Mat& frame) -> bool;

    [[nodiscard]] auto framePeriod() const -> Clock::duration;

private:

    cv::VideoCapture capture_;
    bool loop_;
    Clock::duration period_{};
    Clock::time_point start_;
    std::int64_t frameIndex_ = 0;
    std::int64_t imageCount_ = 0;

    [[nodiscard]] auto readNext(cv::Mat& frame) -> bool;
    void restartClock();
};

#endif // UTILS_VIDEOFILEREADER_HPP
