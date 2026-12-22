#ifndef HANDTRACKING_PALMDETECTIONMODEL_HPP
#define HANDTRACKING_PALMDETECTIONMODEL_HPP

#include "HandTracking/HandRegion.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <string>
#include <vector>

namespace ufeel::internal
{

[[nodiscard]] auto palmAnchors() -> std::vector<cv::Point2f>;

class PalmDetectionModel
{
public:

    explicit PalmDetectionModel(const std::string& modelDirectory);

    [[nodiscard]] auto detect(const cv::Mat& frame) -> std::vector<PalmDetection>;

private:

    my::ModelLoader model_;
    std::vector<cv::Point2f> anchors_;
};

} // namespace ufeel::internal

#endif // HANDTRACKING_PALMDETECTIONMODEL_HPP
