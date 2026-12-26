#ifndef HANDTRACKING_HANDGESTUREMODEL_HPP
#define HANDTRACKING_HANDGESTUREMODEL_HPP

#include "HandTracking/HandLandmarkModel.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace ufeel::internal
{

constexpr std::size_t HAND_GESTURE_COUNT = 8;

using HandGestureScores = std::array<float, HAND_GESTURE_COUNT>;

struct HandGestureFeatures
{
    std::array<float, HAND_LANDMARK_COUNT * 3> landmarks{};
    float handedness = 0.0F;
    std::array<float, HAND_LANDMARK_COUNT * 3> worldLandmarks{};
};

[[nodiscard]] auto gestureFeatures(const HandObservation& hand, cv::Size frameSize)
    -> HandGestureFeatures;

class HandGestureModel
{
public:

    explicit HandGestureModel(const std::string& modelDirectory);

    [[nodiscard]] auto classify(const HandGestureFeatures& features) -> HandGestureScores;

private:

    my::ModelLoader embedder_;
    my::ModelLoader classifier_;
};

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDGESTUREMODEL_HPP
