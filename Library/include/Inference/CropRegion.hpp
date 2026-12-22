#ifndef INFERENCE_CROPREGION_HPP
#define INFERENCE_CROPREGION_HPP

#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

namespace ufeel::internal
{

struct CropRegion
{
    cv::Point2f center;
    float size = 0.0F;
    float angle = 0.0F;

    [[nodiscard]] auto empty() const -> bool;
    [[nodiscard]] auto boundingRect() const -> cv::Rect2f;
    [[nodiscard]] auto imageToCrop(cv::Size outputSize) const -> cv::Mat;
    [[nodiscard]] auto crop(const cv::Mat& frame, int outputSize) const -> cv::Mat;
    [[nodiscard]] auto toFrame(const cv::Point3f& normalized) const -> cv::Point3f;
    [[nodiscard]] auto rotate(const cv::Point3f& point) const -> cv::Point3f;
};

[[nodiscard]] auto isFinite(const cv::Point3f& point) -> bool;

[[nodiscard]] auto normalizeRadians(float angle) -> float;

[[nodiscard]] auto intersectionOverUnion(const cv::Rect2f& first, const cv::Rect2f& second)
    -> float;

} // namespace ufeel::internal

#endif // INFERENCE_CROPREGION_HPP
