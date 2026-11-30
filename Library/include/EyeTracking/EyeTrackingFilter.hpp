#ifndef EYETRACKING_EYETRACKINGFILTER_HPP
#define EYETRACKING_EYETRACKINGFILTER_HPP

#include "opencv2/core/types.hpp"

#include <chrono>
#include <optional>

class EyeTrackingFilter
{
public:

    using Clock = std::chrono::steady_clock;

    void reset();

    auto update(cv::Point2f measurement, double quality, Clock::time_point now) -> cv::Point2f;

private:

    cv::Point2d value_;
    cv::Point2d velocity_;
    std::optional<Clock::time_point> lastTime_;
};

#endif // EYETRACKING_EYETRACKINGFILTER_HPP
