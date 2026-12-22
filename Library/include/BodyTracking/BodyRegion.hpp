#ifndef BODYTRACKING_BODYREGION_HPP
#define BODYTRACKING_BODYREGION_HPP

#include "Inference/CropRegion.hpp"
#include "Inference/Detection.hpp"
#include "opencv2/core/types.hpp"

#include <cstddef>

namespace ufeel::internal
{

constexpr std::size_t BODY_KEYPOINT_COUNT = 4;

using BodyDetection = Detection<BODY_KEYPOINT_COUNT>;

[[nodiscard]] auto regionAround(cv::Point2f hips, cv::Point2f head) -> CropRegion;

} // namespace ufeel::internal

#endif // BODYTRACKING_BODYREGION_HPP
