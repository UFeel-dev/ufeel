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

struct Letterbox
{
    float inputSize = 0.0F;
    float scale = 1.0F;
    cv::Point2f padding;

    [[nodiscard]] auto toFrame(cv::Point2f normalized) const -> cv::Point2f;
};

[[nodiscard]] auto palmAnchors() -> std::vector<cv::Point2f>;

[[nodiscard]] auto decodePalms(
    const std::vector<float>& regressors,
    const std::vector<float>& scores,
    const std::vector<cv::Point2f>& anchors,
    const Letterbox& letterbox
) -> std::vector<PalmDetection>;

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
