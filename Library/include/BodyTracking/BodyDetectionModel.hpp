#ifndef BODYTRACKING_BODYDETECTIONMODEL_HPP
#define BODYTRACKING_BODYDETECTIONMODEL_HPP

#include "BodyTracking/BodyRegion.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <string>
#include <vector>

namespace ufeel::internal
{

class BodyDetectionModel
{
public:

    explicit BodyDetectionModel(const std::string& modelDirectory);

    [[nodiscard]] auto detect(const cv::Mat& frame) -> std::vector<BodyDetection>;

private:

    my::ModelLoader model_;
    std::vector<cv::Point2f> anchors_;
};

} // namespace ufeel::internal

#endif // BODYTRACKING_BODYDETECTIONMODEL_HPP
