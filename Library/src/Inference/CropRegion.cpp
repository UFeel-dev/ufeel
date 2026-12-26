#include "Inference/CropRegion.hpp"

#include "opencv2/core/base.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"

#include <cmath>
#include <numbers>

auto ufeel::internal::CropRegion::empty() const -> bool
{
    return !(size >= 1.0F) || !std::isfinite(center.x) || !std::isfinite(center.y) ||
           !std::isfinite(angle);
}

auto ufeel::internal::CropRegion::boundingRect() const -> cv::Rect2f
{
    if (empty())
    {
        return {};
    }
    return cv::RotatedRect(
               center, cv::Size2f(size, size), angle * 180.0F / std::numbers::pi_v<float>
    )
        .boundingRect2f();
}

auto ufeel::internal::CropRegion::imageToCrop(
    cv::Size outputSize
) const -> cv::Mat
{
    if (empty() || outputSize.width <= 0 || outputSize.height <= 0)
    {
        return {};
    }
    double const cosine = std::cos(angle);
    double const sine = std::sin(angle);
    double const scaleX = outputSize.width / static_cast<double>(size);
    double const scaleY = outputSize.height / static_cast<double>(size);
    cv::Mat transform(2, 3, CV_64F);
    transform.at<double>(0, 0) = scaleX * cosine;
    transform.at<double>(0, 1) = scaleX * sine;
    transform.at<double>(1, 0) = -scaleY * sine;
    transform.at<double>(1, 1) = scaleY * cosine;
    transform.at<double>(0, 2) = (outputSize.width / 2.0) -
                                 (transform.at<double>(0, 0) * center.x) -
                                 (transform.at<double>(0, 1) * center.y);
    transform.at<double>(1, 2) = (outputSize.height / 2.0) -
                                 (transform.at<double>(1, 0) * center.x) -
                                 (transform.at<double>(1, 1) * center.y);
    return transform;
}

auto ufeel::internal::CropRegion::crop(
    const cv::Mat& frame, int outputSize
) const -> cv::Mat
{
    cv::Size const cropSize(outputSize, outputSize);
    auto const transform = imageToCrop(cropSize);
    if (frame.empty() || transform.empty())
    {
        return {};
    }
    cv::Mat output;
    cv::warpAffine(
        frame,
        output,
        transform,
        cropSize,
        cv::INTER_LINEAR,
        cv::BORDER_CONSTANT,
        cv::Scalar::all(0)
    );
    return output;
}

auto ufeel::internal::CropRegion::toFrame(
    const cv::Point3f& normalized
) const -> cv::Point3f
{
    auto const point = rotate((normalized - cv::Point3f(0.5F, 0.5F, 0.0F)) * size);
    return {center.x + point.x, center.y + point.y, point.z};
}

auto ufeel::internal::CropRegion::rotate(
    const cv::Point3f& point
) const -> cv::Point3f
{
    float const cosine = std::cos(angle);
    float const sine = std::sin(angle);
    return {(cosine * point.x) - (sine * point.y), (sine * point.x) + (cosine * point.y), point.z};
}

auto ufeel::internal::isFinite(
    const cv::Point3f& point
) -> bool
{
    return std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z);
}

auto ufeel::internal::normalizeRadians(
    float angle
) -> float
{
    constexpr float twoPi = 2.0F * std::numbers::pi_v<float>;
    return angle - (twoPi * std::floor((angle + std::numbers::pi_v<float>) / twoPi));
}

auto ufeel::internal::intersectionOverUnion(
    const cv::Rect2f& first, const cv::Rect2f& second
) -> float
{
    float const overlap = (first & second).area();
    float const combined = first.area() + second.area() - overlap;
    return combined > 0.0F ? overlap / combined : 0.0F;
}
