#include "Inference/Detection.hpp"

#include "opencv2/core/base.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

auto ufeel::internal::Letterbox::toFrame(
    cv::Point2f normalized
) const -> cv::Point2f
{
    return ((normalized * inputSize) - padding) / scale;
}

auto ufeel::internal::Letterbox::of(
    cv::Size frame, int inputSize
) -> Letterbox
{
    auto const input = static_cast<float>(inputSize);
    auto const width = static_cast<float>(frame.width);
    auto const height = static_cast<float>(frame.height);
    float const scale = std::min(input / width, input / height);
    return {
        .inputSize = input,
        .scale = scale,
        .padding = {(input - (width * scale)) * 0.5F, (input - (height * scale)) * 0.5F},
    };
}

auto ufeel::internal::Letterbox::apply(
    const cv::Mat& frame
) const -> cv::Mat
{
    cv::Mat const frameToInput =
        (cv::Mat_<double>(2, 3) << scale, 0.0, padding.x, 0.0, scale, padding.y);
    cv::Mat input;
    cv::warpAffine(
        frame,
        input,
        frameToInput,
        cv::Size(static_cast<int>(inputSize), static_cast<int>(inputSize)),
        cv::INTER_LINEAR,
        cv::BORDER_CONSTANT,
        cv::Scalar::all(0)
    );
    return input;
}

auto ufeel::internal::anchorCenters(
    int inputSize, std::span<const AnchorLayer> layers
) -> std::vector<cv::Point2f>
{
    std::vector<cv::Point2f> anchors;
    for (auto const& layer : layers)
    {
        int const cells = inputSize / layer.stride;
        for (int y = 0; y < cells; ++y)
        {
            for (int x = 0; x < cells; ++x)
            {
                cv::Point2f const anchor(
                    (static_cast<float>(x) + 0.5F) / static_cast<float>(cells),
                    (static_cast<float>(y) + 0.5F) / static_cast<float>(cells)
                );
                anchors.insert(
                    anchors.end(), static_cast<std::size_t>(layer.anchorsPerCell), anchor
                );
            }
        }
    }
    return anchors;
}

auto ufeel::internal::sigmoid(
    float value
) -> float
{
    constexpr float clip = 100.0F;
    return 1.0F / (1.0F + std::exp(-std::clamp(value, -clip, clip)));
}
