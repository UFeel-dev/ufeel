#include "Emotions/Inference/FaceDetector.hpp"

#include "opencv2/core/cvstd_wrapper.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/dnn/dnn.hpp"
#include "opencv2/imgproc.hpp"
#include "opencv2/objdetect/face.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{

constexpr int kFirstEyeColumn = 4;
constexpr int kSecondEyeColumn = 6;

auto requireDetector(
    cv::Ptr<cv::FaceDetectorYN> detector, const std::string& error
) -> cv::Ptr<cv::FaceDetectorYN>
{
    if (detector.empty())
    {
        throw std::runtime_error(error);
    }

    return detector;
}

} // namespace

FaceDetector::FaceDetector(
    const std::string& modelPath, float scoreThreshold, int maxSide, float nmsThreshold, int topK
)
    : detector_(requireDetector(
          cv::FaceDetectorYN::create(
              modelPath,
              "",
              cv::Size(320, 320),
              scoreThreshold,
              nmsThreshold,
              topK,
              cv::dnn::DNN_BACKEND_OPENCV,
              cv::dnn::DNN_TARGET_CPU
          ),
          "Failed to load face detector: " + modelPath
      ))
    , maxSide_(maxSide)
{
}

FaceDetector::FaceDetector(
    cv::Ptr<cv::FaceDetectorYN> detector, int maxSide, DetectorTag tag
)
    : detector_(requireDetector(std::move(detector), "Face detector must not be null"))
    , maxSide_(maxSide)
{
    static_cast<void>(tag);
}

auto FaceDetector::fromDetector(
    cv::Ptr<cv::FaceDetectorYN> detector, int maxSide
) -> FaceDetector
{
    return {std::move(detector), maxSide, DetectorTag{}};
}

auto FaceDetector::detect(
    const cv::Mat& image
) -> std::optional<FaceDetection>
{
    const double scale =
        std::min(1.0, static_cast<double>(maxSide_) / std::max(image.cols, image.rows));
    cv::Mat input = image;
    if (scale < 1.0)
    {
        cv::resize(image, input, cv::Size(), scale, scale, cv::INTER_AREA);
    }
    detector_->setInputSize(input.size());

    cv::Mat faces;
    detector_->detect(input, faces);

    if (faces.empty())
    {
        return std::nullopt;
    }

    int largest = 0;
    float largestArea = 0.0F;
    for (int row = 0; row < faces.rows; ++row)
    {
        const float area = faces.at<float>(row, 2) * faces.at<float>(row, 3);
        if (area > largestArea)
        {
            largestArea = area;
            largest = row;
        }
    }

    const auto* face = faces.ptr<float>(largest);
    const auto toImage = static_cast<float>(1.0 / scale);

    cv::Point2f first(face[kFirstEyeColumn] * toImage, face[kFirstEyeColumn + 1] * toImage);
    cv::Point2f second(face[kSecondEyeColumn] * toImage, face[kSecondEyeColumn + 1] * toImage);
    if (first.x > second.x)
    {
        std::swap(first, second);
    }

    return FaceDetection{
        .box =
            cv::Rect2f(face[0] * toImage, face[1] * toImage, face[2] * toImage, face[3] * toImage),
        .leftEye = first,
        .rightEye = second,
    };
}
