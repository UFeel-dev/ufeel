#include "HandTracking/HandSmoother.hpp"

#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <array>

namespace
{

constexpr float IMAGE_MINIMUM_CUTOFF = 0.05F;
constexpr float IMAGE_BETA = 80.0F;
constexpr float WORLD_MINIMUM_CUTOFF = 0.1F;
constexpr float WORLD_BETA = 40.0F;

} // namespace

ufeel::internal::HandSmoother::HandSmoother()
    : image_(IMAGE_MINIMUM_CUTOFF, IMAGE_BETA)
    , world_(WORLD_MINIMUM_CUTOFF, WORLD_BETA)
{
}

void ufeel::internal::HandSmoother::smooth(
    std::array<cv::Point3f, HAND_LANDMARK_COUNT>& image,
    std::array<cv::Point3f, HAND_LANDMARK_COUNT>& world,
    float handSize,
    float seconds
)
{
    image_.smooth(image, seconds, handSize > 1.0F ? 1.0F / handSize : 1.0F);
    world_.smooth(world, seconds);
}

void ufeel::internal::HandSmoother::reset()
{
    image_.reset();
    world_.reset();
}
