#ifndef LIBRARY_BODYTRACKING_SIGNALLER_HPP
#define LIBRARY_BODYTRACKING_SIGNALLER_HPP

#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyPose.hpp"
#include "BodyTracking/BodyRegion.hpp"
#include "opencv2/core/types.hpp"

#include <cmath>
#include <cstddef>
#include <numbers>

namespace signaller
{

inline constexpr float SHOULDERS = 160.0F;
inline constexpr float UPPER_ARM = 90.0F;
inline constexpr float PIXELS_PER_METRE = 400.0F;

inline auto reach(
    float angle, float outward
) -> cv::Point3f
{
    float const radians = angle * std::numbers::pi_v<float> / 180.0F;
    return {std::sin(radians) * outward * UPPER_ARM, std::cos(radians) * UPPER_ARM, 0.0F};
}

inline auto standing(
    cv::Point2f chest, float leftAngle, float rightAngle
) -> ufeel::internal::BodyObservation
{
    namespace body = ufeel::internal::body;
    ufeel::internal::BodyObservation observation;
    observation.presence = 0.95F;
    observation.visibility.fill(0.9F);
    observation.image.fill({chest.x, chest.y, 0.0F});
    observation.image.at(body::NOSE) = {chest.x, chest.y - 100.0F, 0.0F};

    auto const raise = [&](std::size_t shoulder, float angle, float outward) -> void {
        cv::Point3f const base(chest.x + (outward * SHOULDERS * 0.5F), chest.y, 0.0F);
        observation.image.at(shoulder) = base;
        observation.image.at(shoulder + 2) = base + reach(angle, outward);
        observation.image.at(shoulder + 4) = base + (reach(angle, outward) * 2.0F);
    };
    raise(body::LEFT_SHOULDER, leftAngle, 1.0F);
    raise(body::RIGHT_SHOULDER, rightAngle, -1.0F);
    for (std::size_t index = 0; index < observation.image.size(); ++index)
    {
        observation.world.at(index) = observation.image.at(index) / PIXELS_PER_METRE;
    }
    observation.next =
        ufeel::internal::regionAround({chest.x, chest.y + 200.0F}, {chest.x, chest.y - 100.0F});
    return observation;
}

} // namespace signaller

#endif // LIBRARY_BODYTRACKING_SIGNALLER_HPP
