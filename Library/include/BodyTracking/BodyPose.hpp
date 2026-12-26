#ifndef BODYTRACKING_BODYPOSE_HPP
#define BODYTRACKING_BODYPOSE_HPP

#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <cstddef>

namespace ufeel::internal
{

namespace body
{

constexpr std::size_t NOSE = 0;
constexpr std::size_t LEFT_SHOULDER = 11;
constexpr std::size_t RIGHT_SHOULDER = 12;
constexpr std::size_t LEFT_ELBOW = 13;
constexpr std::size_t RIGHT_ELBOW = 14;
constexpr std::size_t LEFT_WRIST = 15;
constexpr std::size_t RIGHT_WRIST = 16;

} // namespace body

constexpr float VISIBLE = 0.5F;

[[nodiscard]] auto describeBody(const BodyObservation& observation, cv::Size frameSize) -> Body;

} // namespace ufeel::internal

#endif // BODYTRACKING_BODYPOSE_HPP
