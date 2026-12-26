#include "BodyTracking/BodyRegion.hpp"

#include "Inference/CropRegion.hpp"
#include "opencv2/core/types.hpp"

#include <cmath>
#include <numbers>

auto ufeel::internal::regionAround(
    cv::Point2f hips, cv::Point2f head
) -> CropRegion
{
    constexpr float margin = 1.25F;
    auto const up = head - hips;
    return {
        .center = hips,
        .size = 2.0F * std::hypot(up.x, up.y) * margin,
        .angle = normalizeRadians((std::numbers::pi_v<float> * 0.5F) - std::atan2(-up.y, up.x)),
    };
}
