#ifndef HANDTRACKING_HANDSMOOTHER_HPP
#define HANDTRACKING_HANDSMOOTHER_HPP

#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/OneEuroFilter.hpp"
#include "opencv2/core/types.hpp"

#include <array>

namespace ufeel::internal
{

class HandSmoother
{
public:

    HandSmoother();

    void smooth(
        std::array<cv::Point3f, HAND_LANDMARK_COUNT>& image,
        std::array<cv::Point3f, HAND_LANDMARK_COUNT>& world,
        float handSize,
        float seconds
    );
    void reset();

private:

    PointSmoother<HAND_LANDMARK_COUNT> image_;
    PointSmoother<HAND_LANDMARK_COUNT> world_;
};

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDSMOOTHER_HPP
