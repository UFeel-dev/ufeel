#ifndef EMOTIONS_INFERENCE_FACECROP_HPP
#define EMOTIONS_INFERENCE_FACECROP_HPP

#include "FaceDetector.hpp"
#include "opencv2/core/mat.hpp"

#include <optional>

struct FaceCropSettings
{
    float scale = 1.0F;
    float shiftY = 0.0F;
    bool alignEyes = true;
};

[[nodiscard]] auto cropFace(
    const cv::Mat& image, const FaceDetection& face, int size, const FaceCropSettings& settings
) -> std::optional<cv::Mat>;

class FaceCrop
{
public:

    FaceCrop(FaceDetector detector, int size, FaceCropSettings settings = {});

    [[nodiscard]] auto operator()(const cv::Mat& image) -> std::optional<cv::Mat>;

private:

    FaceDetector detector_;
    int size_;
    FaceCropSettings settings_;
};

#endif // EMOTIONS_INFERENCE_FACECROP_HPP
