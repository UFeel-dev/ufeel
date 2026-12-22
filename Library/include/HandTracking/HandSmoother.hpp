#ifndef HANDTRACKING_HANDSMOOTHER_HPP
#define HANDTRACKING_HANDSMOOTHER_HPP

#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <optional>

namespace ufeel::internal
{

class OneEuroFilter
{
public:

    OneEuroFilter(float minimumCutoff, float beta, float derivativeCutoff);

    [[nodiscard]] auto filter(float value, float seconds, float valueScale = 1.0F) -> float;
    void reset();

private:

    float minimumCutoff_;
    float beta_;
    float derivativeCutoff_;
    std::optional<float> value_;
    float rawValue_ = 0.0F;
    float derivative_ = 0.0F;
};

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

    std::array<OneEuroFilter, HAND_LANDMARK_COUNT * 3> image_;
    std::array<OneEuroFilter, HAND_LANDMARK_COUNT * 3> world_;
};

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDSMOOTHER_HPP
