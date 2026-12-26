#include "EyeTracking/EyeTrackingFilter.hpp"

#include "opencv2/core/types.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace
{

constexpr auto FIXATION_WINDOW = std::chrono::milliseconds(400);
constexpr auto MAXIMUM_FRAME_GAP = std::chrono::milliseconds(500);
constexpr double JUMP_DEVIATIONS = 3.0;
constexpr double NOISE_LEARNING_RATE = 0.05;
constexpr double MINIMUM_NOISE_RATIO = 0.25;
constexpr double MINIMUM_WEIGHT = 0.25;

} // namespace

EyeTrackingFilter::EyeTrackingFilter(
    double expectedNoise
)
    : expectedNoise_(expectedNoise)
    , variance_(expectedNoise * expectedNoise)
{
}

void EyeTrackingFilter::reset()
{
    fixation_.clear();
    jump_.reset();
}

auto EyeTrackingFilter::update(
    cv::Point2f measurement, double quality, Clock::time_point now
) -> cv::Point2f
{
    if (!std::isfinite(measurement.x) || !std::isfinite(measurement.y))
    {
        return fixation_.empty() ? cv::Point2f{} : cv::Point2f(average());
    }

    auto latest = now;
    if (jump_)
    {
        latest = jump_->time;
    }
    else if (!fixation_.empty())
    {
        latest = fixation_.back().time;
    }
    if (now <= latest || now - latest >= MAXIMUM_FRAME_GAP)
    {
        reset();
    }

    double const safeQuality = std::isfinite(quality) ? std::clamp(quality, 0.0, 1.0) : 0.0;
    Sample const sample{
        .point = cv::Point2d(measurement),
        .weight = std::max(safeQuality, MINIMUM_WEIGHT),
        .time = now,
    };
    if (fixation_.empty())
    {
        fixation_.push_back(sample);
        return measurement;
    }

    auto const center = average();
    auto const offset = sample.point - center;
    double const distance = cv::norm(offset);
    bool const outside = distance > JUMP_DEVIATIONS * std::sqrt(variance_);
    learnNoise(distance);
    if (outside && !jump_)
    {
        jump_ = sample;
        return cv::Point2f(center);
    }
    if (outside && offset.dot(jump_->point - center) > 0.0)
    {
        fixation_.assign({*jump_, sample});
    }
    else if (!outside)
    {
        fixation_.push_back(sample);
    }
    jump_.reset();
    while (fixation_.size() > 1 && now - fixation_.front().time > FIXATION_WINDOW)
    {
        fixation_.pop_front();
    }
    return cv::Point2f(average());
}

auto EyeTrackingFilter::average() const -> cv::Point2d
{
    cv::Point2d sum;
    double weight = 0.0;
    for (auto const& sample : fixation_)
    {
        sum += sample.point * sample.weight;
        weight += sample.weight;
    }
    return sum * (1.0 / weight);
}

void EyeTrackingFilter::learnNoise(
    double distance
)
{
    double const deviation =
        std::min(distance * distance / 2.0, JUMP_DEVIATIONS * JUMP_DEVIATIONS * variance_);
    double const minimum = MINIMUM_NOISE_RATIO * expectedNoise_;
    variance_ =
        std::max(variance_ + ((deviation - variance_) * NOISE_LEARNING_RATE), minimum * minimum);
}
