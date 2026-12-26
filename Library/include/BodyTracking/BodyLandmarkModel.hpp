#ifndef BODYTRACKING_BODYLANDMARKMODEL_HPP
#define BODYTRACKING_BODYLANDMARKMODEL_HPP

#include "BodyTracking/BodyTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <optional>
#include <span>
#include <string>

namespace ufeel::internal
{

struct BodyObservation
{
    std::array<cv::Point3f, BODY_LANDMARK_COUNT> image{};
    std::array<cv::Point3f, BODY_LANDMARK_COUNT> world{};
    std::array<float, BODY_LANDMARK_COUNT> visibility{};
    float presence = 0.0F;
    CropRegion next;
};

[[nodiscard]] auto
refineWithHeatmap(cv::Point2f point, std::span<const float> heatmap, int landmark) -> cv::Point2f;

class BodyLandmarkModel
{
public:

    explicit BodyLandmarkModel(const std::string& modelDirectory);

    [[nodiscard]] auto run(const cv::Mat& frame, const CropRegion& region)
        -> std::optional<BodyObservation>;

private:

    my::ModelLoader model_;
};

} // namespace ufeel::internal

#endif // BODYTRACKING_BODYLANDMARKMODEL_HPP
