#ifndef HANDTRACKING_HANDLANDMARKMODEL_HPP
#define HANDTRACKING_HANDLANDMARKMODEL_HPP

#include "HandTracking/HandRegion.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <optional>
#include <string>

namespace ufeel::internal
{

struct HandObservation
{
    std::array<cv::Point3f, HAND_LANDMARK_COUNT> image{};
    std::array<cv::Point3f, HAND_LANDMARK_COUNT> world{};
    float presence = 0.0F;
    // ! above 0.5 means a right hand only on frames that are not mirrored
    float rightHandScore = 0.0F;
};

class HandLandmarkModel
{
public:

    explicit HandLandmarkModel(const std::string& modelDirectory);

    [[nodiscard]] auto run(const cv::Mat& frame, const CropRegion& region)
        -> std::optional<HandObservation>;

private:

    my::ModelLoader model_;
};

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDLANDMARKMODEL_HPP
