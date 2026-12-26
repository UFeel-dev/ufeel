#ifndef EMOTIONS_INFERENCE_FACEDETECTOR_HPP
#define EMOTIONS_INFERENCE_FACEDETECTOR_HPP

#include "opencv2/core/cvstd_wrapper.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/objdetect/face.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

struct FaceDetection
{
    cv::Rect2f box;
    cv::Point2f leftEye;
    cv::Point2f rightEye;
    /** Right eye, left eye, nose tip, right and left mouth corners of the person. */
    std::array<cv::Point2f, 5> landmarks{};
};

class FaceDetector
{
public:

    static constexpr int kDefaultMaxSide = 640;

    explicit FaceDetector(
        const std::string& modelPath,
        float scoreThreshold = 0.8F,
        int maxSide = kDefaultMaxSide,
        float nmsThreshold = 0.3F,
        int topK = 5000
    );

    [[nodiscard]] static auto
    fromDetector(cv::Ptr<cv::FaceDetectorYN> detector, int maxSide = kDefaultMaxSide)
        -> FaceDetector;

    /** The largest face, or the one at the followed place (normalized) when there is one. */
    [[nodiscard]] auto
    detect(const cv::Mat& image, const std::optional<cv::Rect2f>& followed = std::nullopt)
        -> std::optional<FaceDetection>;
    [[nodiscard]] auto detectAll(const cv::Mat& image) -> std::vector<FaceDetection>;

private:

    struct DetectorTag
    {
    };

    FaceDetector(cv::Ptr<cv::FaceDetectorYN> detector, int maxSide, DetectorTag tag);

    cv::Ptr<cv::FaceDetectorYN> detector_;
    int maxSide_;
};

#endif // EMOTIONS_INFERENCE_FACEDETECTOR_HPP
