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
#include <ranges>

namespace
{

constexpr double SAMPLE_LIFETIME_SECONDS = 300.0;
constexpr double OFFSET_PRIOR = 0.25;
constexpr double SLOPE_PRIOR = 1.0;
constexpr double MAXIMUM_OFFSET = 0.35;
constexpr double MAXIMUM_SLOPE = 0.6;
constexpr double LOCAL_RADIUS = 0.15;
constexpr double LOCAL_PRIOR = 0.15;
constexpr double MINIMUM_GLOBAL_SPAN = 0.4;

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
    cv::Point2d const point(estimate.x, estimate.y);
    cv::Point2d const globallyCorrected = global(point);

    cv::Point2d residual;
    double totalWeight = LOCAL_PRIOR;
    for (auto const& sample : samples_)
    {
        cv::Point2d const offset = point - sample.estimate;
        double const weight =
            sample.weight * std::exp(-offset.dot(offset) / (2.0 * LOCAL_RADIUS * LOCAL_RADIUS));
        residual += weight * (sample.target - global(sample.estimate));
        totalWeight += weight;
    }
    residual *= 1.0 / totalWeight;
    double const length = std::hypot(residual.x, residual.y);
    if (length > MAXIMUM_OFFSET)
    {
        residual *= MAXIMUM_OFFSET / length;
    }

    return {
        static_cast<float>(globallyCorrected.x + residual.x),
        static_cast<float>(globallyCorrected.y + residual.y)};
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

auto EyeTrackingDriftCorrection::global(
    cv::Point2d estimate
) const -> cv::Point2d
{
    double const u = estimate.x - 0.5;
    double const v = estimate.y - 0.5;
    auto const shift = [u, v](const std::array<double, 3>& axis) -> double {
        return axis.at(0) + (axis.at(1) * u) + (axis.at(2) * v);
    };
    return {estimate.x + shift(correction_.at(0)), estimate.y + shift(correction_.at(1))};
}

auto EyeTrackingDriftCorrection::coversTheScreen() const -> bool
{
    auto const [minimumX, maximumX] =
        std::ranges::minmax(samples_ | std::views::transform([](const Sample& sample) -> double {
                                return sample.target.x;
                            }));
    auto const [minimumY, maximumY] =
        std::ranges::minmax(samples_ | std::views::transform([](const Sample& sample) -> double {
                                return sample.target.y;
                            }));
    return maximumX - minimumX >= MINIMUM_GLOBAL_SPAN && maximumY - minimumY >= MINIMUM_GLOBAL_SPAN;
}

void EyeTrackingDriftCorrection::refit()
{
    correction_ = {};
    if (samples_.empty())
    {
        return;
    }

    auto const newest = samples_.back().time;
    for (auto& sample : samples_)
    {
        double const age = std::chrono::duration<double>(newest - sample.time).count();
        sample.weight = std::exp(-std::max(age, 0.0) / SAMPLE_LIFETIME_SECONDS);
    }
    if (coversTheScreen())
    {
        fitGlobal();
    }
}

void EyeTrackingDriftCorrection::fitGlobal()
{
    cv::Matx33d normal = cv::Matx33d::diag({OFFSET_PRIOR, SLOPE_PRIOR, SLOPE_PRIOR});
    cv::Matx<double, 3, 2> residuals;
    for (auto const& sample : samples_)
    {
        cv::Vec3d const row(1.0, sample.estimate.x - 0.5, sample.estimate.y - 0.5);
        normal += sample.weight * (row * row.t());
        cv::Matx12d const residual(
            sample.target.x - sample.estimate.x, sample.target.y - sample.estimate.y
        );
        residuals += sample.weight * (row * residual);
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
