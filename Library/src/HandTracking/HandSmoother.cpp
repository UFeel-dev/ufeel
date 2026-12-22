#include "HandTracking/HandSmoother.hpp"

#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

namespace
{

constexpr float IMAGE_MINIMUM_CUTOFF = 0.05F;
constexpr float IMAGE_BETA = 80.0F;
constexpr float WORLD_MINIMUM_CUTOFF = 0.1F;
constexpr float WORLD_BETA = 40.0F;
constexpr float DERIVATIVE_CUTOFF = 1.0F;

[[nodiscard]] auto smoothingFactor(
    float cutoff, float seconds
) -> float
{
    float const timeConstant = 1.0F / (2.0F * std::numbers::pi_v<float> * cutoff);
    return 1.0F / (1.0F + (timeConstant / seconds));
}

template <std::size_t... Indices>
[[nodiscard]] auto makeFilters(
    float minimumCutoff, float beta, std::index_sequence<Indices...> /*indices*/
) -> std::array<ufeel::internal::OneEuroFilter, sizeof...(Indices)>
{
    return {
        ((void)Indices, ufeel::internal::OneEuroFilter(minimumCutoff, beta, DERIVATIVE_CUTOFF))...};
}

void smoothPoints(
    std::array<cv::Point3f, HAND_LANDMARK_COUNT>& points,
    std::array<ufeel::internal::OneEuroFilter, HAND_LANDMARK_COUNT * 3>& filters,
    float seconds,
    float valueScale
)
{
    for (std::size_t index = 0; index < points.size(); ++index)
    {
        auto& point = points.at(index);
        point.x = filters.at(index * 3).filter(point.x, seconds, valueScale);
        point.y = filters.at((index * 3) + 1).filter(point.y, seconds, valueScale);
        point.z = filters.at((index * 3) + 2).filter(point.z, seconds, valueScale);
    }
}

} // namespace

ufeel::internal::OneEuroFilter::OneEuroFilter(
    float minimumCutoff, float beta, float derivativeCutoff
)
    : minimumCutoff_(minimumCutoff)
    , beta_(beta)
    , derivativeCutoff_(derivativeCutoff)
{
}

auto ufeel::internal::OneEuroFilter::filter(
    float value, float seconds, float valueScale
) -> float
{
    if (!value_)
    {
        value_ = value;
        rawValue_ = value;
        derivative_ = 0.0F;
        return value;
    }
    if (!(seconds > 0.0F))
    {
        return *value_;
    }

    float const speed = (value - rawValue_) * valueScale / seconds;
    rawValue_ = value;
    derivative_ += smoothingFactor(derivativeCutoff_, seconds) * (speed - derivative_);
    float const cutoff = minimumCutoff_ + (beta_ * std::abs(derivative_));
    *value_ += smoothingFactor(cutoff, seconds) * (value - *value_);
    return *value_;
}

void ufeel::internal::OneEuroFilter::reset()
{
    value_.reset();
    derivative_ = 0.0F;
}

ufeel::internal::HandSmoother::HandSmoother()
    : image_(makeFilters(
          IMAGE_MINIMUM_CUTOFF, IMAGE_BETA, std::make_index_sequence<HAND_LANDMARK_COUNT * 3>()
      ))
    , world_(makeFilters(
          WORLD_MINIMUM_CUTOFF, WORLD_BETA, std::make_index_sequence<HAND_LANDMARK_COUNT * 3>()
      ))
{
}

void ufeel::internal::HandSmoother::smooth(
    std::array<cv::Point3f, HAND_LANDMARK_COUNT>& image,
    std::array<cv::Point3f, HAND_LANDMARK_COUNT>& world,
    float handSize,
    float seconds
)
{
    smoothPoints(image, image_, seconds, handSize > 1.0F ? 1.0F / handSize : 1.0F);
    smoothPoints(world, world_, seconds, 1.0F);
}

void ufeel::internal::HandSmoother::reset()
{
    for (auto& filter : image_)
    {
        filter.reset();
    }
    for (auto& filter : world_)
    {
        filter.reset();
    }
}
