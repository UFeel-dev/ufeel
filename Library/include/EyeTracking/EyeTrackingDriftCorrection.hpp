#ifndef EYETRACKING_EYETRACKINGDRIFTCORRECTION_HPP
#define EYETRACKING_EYETRACKINGDRIFTCORRECTION_HPP

#include "opencv2/core/types.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <deque>

class EyeTrackingDriftCorrection
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr std::size_t MAXIMUM_SAMPLES = 24;

    void addSample(cv::Point2f estimate, cv::Point2f target, Clock::time_point now);
    [[nodiscard]] auto apply(cv::Point2f estimate) const -> cv::Point2f;
    void reset();
    [[nodiscard]] auto sampleCount() const -> std::size_t;

private:

    struct Sample
    {
        cv::Point2d estimate;
        cv::Point2d target;
        Clock::time_point time;
    };

    void refit();

    std::deque<Sample> samples_;
    std::array<std::array<double, 3>, 2> correction_{};
};

#endif // EYETRACKING_EYETRACKINGDRIFTCORRECTION_HPP
