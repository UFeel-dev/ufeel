#include "EyeTracking/EyeTrackingFilter.hpp"

#include "opencv2/core/types.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

namespace
{

constexpr double MINIMUM_CUTOFF = 0.6;
constexpr double LOW_QUALITY_CUTOFF_RATIO = 0.5;
constexpr double SPEED_COEFFICIENT = 4.0;
constexpr double VELOCITY_CUTOFF = 1.0;
constexpr double MAXIMUM_FRAME_GAP = 0.5;

[[nodiscard]] auto smoothingFactor(
    double cutoff, double dt
) -> double
{
    double const timeConstant = 1.0 / (2.0 * std::numbers::pi * cutoff);
    return 1.0 / (1.0 + (timeConstant / dt));
}

} // namespace

void EyeTrackingFilter::reset()
{
    value_ = {};
    velocity_ = {};
    lastTime_.reset();
}

auto EyeTrackingFilter::update(
    cv::Point2f measurement, double quality, Clock::time_point now
) -> cv::Point2f
{
    if (!std::isfinite(measurement.x) || !std::isfinite(measurement.y))
    {
        return lastTime_ ? cv::Point2f(value_) : cv::Point2f{};
    }

    cv::Point2d const point(measurement.x, measurement.y);
    double const dt =
        lastTime_ ? std::chrono::duration<double>(now - *lastTime_).count() : MAXIMUM_FRAME_GAP;
    if (!std::isfinite(dt) || dt <= 0.0 || dt >= MAXIMUM_FRAME_GAP)
    {
        value_ = point;
        velocity_ = {};
        lastTime_ = now;
        return measurement;
    }
    lastTime_ = now;

    cv::Point2d const rawVelocity = (point - value_) * (1.0 / dt);
    velocity_ += (rawVelocity - velocity_) * smoothingFactor(VELOCITY_CUTOFF, dt);

    double const safeQuality = std::isfinite(quality) ? std::clamp(quality, 0.0, 1.0) : 0.0;
    double const cutoff = (MINIMUM_CUTOFF * (LOW_QUALITY_CUTOFF_RATIO +
                                             ((1.0 - LOW_QUALITY_CUTOFF_RATIO) * safeQuality))) +
                          (SPEED_COEFFICIENT * cv::norm(velocity_));
    value_ += (point - value_) * smoothingFactor(cutoff, dt);
    return {
        static_cast<float>(std::clamp(value_.x, 0.0, 1.0)),
        static_cast<float>(std::clamp(value_.y, 0.0, 1.0))};
}
