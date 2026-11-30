#include "EyeTracking/EyeTrackingDriftCorrection.hpp"

#include "opencv2/core.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>

namespace
{

constexpr double SAMPLE_LIFETIME_SECONDS = 300.0;
constexpr double OFFSET_PRIOR = 0.25;
constexpr double SLOPE_PRIOR = 1.0;
constexpr double MAXIMUM_OFFSET = 0.35;
constexpr double MAXIMUM_SLOPE = 0.6;

} // namespace

void EyeTrackingDriftCorrection::addSample(
    cv::Point2f estimate, cv::Point2f target, Clock::time_point now
)
{
    if (!std::isfinite(estimate.x) || !std::isfinite(estimate.y) || !std::isfinite(target.x) ||
        !std::isfinite(target.y))
    {
        return;
    }
    samples_.push_back({.estimate = estimate, .target = target, .time = now});
    while (samples_.size() > MAXIMUM_SAMPLES)
    {
        samples_.pop_front();
    }
    refit();
}

auto EyeTrackingDriftCorrection::apply(
    cv::Point2f estimate
) const -> cv::Point2f
{
    double const u = static_cast<double>(estimate.x) - 0.5;
    double const v = static_cast<double>(estimate.y) - 0.5;
    auto const shift = [u, v](const std::array<double, 3>& axis) -> double {
        return axis.at(0) + (axis.at(1) * u) + (axis.at(2) * v);
    };
    return {
        estimate.x + static_cast<float>(shift(correction_.at(0))),
        estimate.y + static_cast<float>(shift(correction_.at(1)))};
}

void EyeTrackingDriftCorrection::reset()
{
    samples_.clear();
    correction_ = {};
}

auto EyeTrackingDriftCorrection::sampleCount() const -> std::size_t
{
    return samples_.size();
}

void EyeTrackingDriftCorrection::refit()
{
    correction_ = {};
    if (samples_.empty())
    {
        return;
    }

    auto const newest = samples_.back().time;
    cv::Matx33d normal = cv::Matx33d::diag({OFFSET_PRIOR, SLOPE_PRIOR, SLOPE_PRIOR});
    cv::Matx<double, 3, 2> residuals;
    for (auto const& sample : samples_)
    {
        double const age = std::chrono::duration<double>(newest - sample.time).count();
        double const weight = std::exp(-std::max(age, 0.0) / SAMPLE_LIFETIME_SECONDS);
        cv::Vec3d const row(1.0, sample.estimate.x - 0.5, sample.estimate.y - 0.5);
        normal += weight * (row * row.t());
        cv::Matx12d const residual(
            sample.target.x - sample.estimate.x, sample.target.y - sample.estimate.y
        );
        residuals += weight * (row * residual);
    }

    cv::Mat solution;
    if (!cv::solve(cv::Mat(normal), cv::Mat(residuals), solution, cv::DECOMP_CHOLESKY) ||
        !cv::checkRange(solution))
    {
        return;
    }
    for (std::size_t axis = 0; axis < correction_.size(); ++axis)
    {
        auto const column = static_cast<int>(axis);
        correction_.at(axis) = {
            std::clamp(solution.at<double>(0, column), -MAXIMUM_OFFSET, MAXIMUM_OFFSET),
            std::clamp(solution.at<double>(1, column), -MAXIMUM_SLOPE, MAXIMUM_SLOPE),
            std::clamp(solution.at<double>(2, column), -MAXIMUM_SLOPE, MAXIMUM_SLOPE),
        };
    }
}
