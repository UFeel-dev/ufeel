#ifndef EMOTIONS_INFERENCE_FACECROP_HPP
#define EMOTIONS_INFERENCE_FACECROP_HPP

#include "FaceDetector.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <optional>

struct FaceCropSettings
{
    float scale = 1.0F;
    float shiftY = 0.0F;
    bool alignEyes = true;
};

struct CroppedFace
{
    cv::Mat image;
    cv::Rect2f box;
};

[[nodiscard]] auto cropFace(
    const cv::Mat& image, const FaceDetection& face, int size, const FaceCropSettings& settings
) -> std::optional<cv::Mat>;

class FaceCrop
{
public:

    FaceCrop(FaceDetector detector, int size, FaceCropSettings settings = {});

    [[nodiscard]] auto operator()(const cv::Mat& image) -> std::optional<cv::Mat>;
    [[nodiscard]] auto crop(const cv::Mat& image) -> std::optional<CroppedFace>;
    void follow(const std::optional<cv::Rect2f>& face);

private:

    FaceDetector detector_;
    int size_;
    FaceCropSettings settings_;
    std::optional<cv::Rect2f> followed_;
};

#endif // EMOTIONS_INFERENCE_FACECROP_HPP
