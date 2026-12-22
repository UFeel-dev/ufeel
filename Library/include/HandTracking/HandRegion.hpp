#ifndef HANDTRACKING_HANDREGION_HPP
#define HANDTRACKING_HANDREGION_HPP

#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Inference/Detection.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>

namespace ufeel::internal
{

constexpr std::size_t PALM_KEYPOINT_COUNT = 7;

using PalmDetection = Detection<PALM_KEYPOINT_COUNT>;

[[nodiscard]] auto regionFromPalm(const PalmDetection& palm) -> CropRegion;
[[nodiscard]] auto
regionFromLandmarks(const std::array<cv::Point3f, HAND_LANDMARK_COUNT>& landmarks) -> CropRegion;

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDREGION_HPP
