#ifndef EYETRACKING_EYETRACKINGFILTER_HPP
#define EYETRACKING_EYETRACKINGFILTER_HPP

#include "opencv2/core/types.hpp"

#include <chrono>
#include <deque>
#include <optional>

class EyeTrackingFilter
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr double POSITION_NOISE = 0.02;

    explicit EyeTrackingFilter(double expectedNoise = POSITION_NOISE);

    void reset();

    auto update(cv::Point2f measurement, double quality, Clock::time_point now) -> cv::Point2f;

private:

    struct Sample
    {
        cv::Point2d point;
        double weight = 0.0;
        Clock::time_point time;
    };

    [[nodiscard]] auto average() const -> cv::Point2d;
    void learnNoise(double distance);

    double expectedNoise_;
    double variance_;
    std::deque<Sample> fixation_;
    std::optional<Sample> jump_;
};

#endif // EYETRACKING_EYETRACKINGFILTER_HPP
