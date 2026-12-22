#include "Emotions/Inference/FaceDetector.hpp"

#include "opencv2/core/cvstd_wrapper.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/core/utility.hpp"
#include "opencv2/dnn/dnn.hpp"
#include "opencv2/imgproc.hpp"
#include "opencv2/objdetect/face.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr std::ptrdiff_t kLandmarksColumn = 4;
constexpr int kMaximumThreads = 3;

// ! opencv keeps one thread count for the whole process
void limitThreads()
{
    const int limit = std::clamp(cv::getNumberOfCPUs() / 2, 1, kMaximumThreads);
    if (cv::getNumThreads() > limit)
    {
        cv::setNumThreads(limit);
    }
}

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
    limitThreads();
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
    const cv::Mat& image, const std::optional<cv::Rect2f>& followed
) -> std::optional<FaceDetection>
{
    const auto faces = detectAll(image);
    if (faces.empty())
    {
        return std::nullopt;
    }

    if (followed && faces.size() > 1)
    {
        const auto width = static_cast<float>(image.cols);
        const auto height = static_cast<float>(image.rows);
        const cv::Rect2f place(
            followed->x * width,
            followed->y * height,
            followed->width * width,
            followed->height * height
        );
        const auto overlap = [&place](const FaceDetection& face) -> float {
            return (face.box & place).area();
        };
        const auto closest = std::ranges::max_element(faces, {}, overlap);
        if (overlap(*closest) > 0.0F)
        {
            return *closest;
        }
    }
    return *std::ranges::max_element(faces, {}, [](const FaceDetection& face) -> float {
        return face.box.area();
    });
}

auto FaceDetector::detectAll(
    const cv::Mat& image
) -> std::vector<FaceDetection>
{
    const double scale =
        std::min(1.0, static_cast<double>(maxSide_) / std::max(image.cols, image.rows));
    cv::Mat input = image;
    if (scale < 1.0)
    {
        cv::resize(image, input, cv::Size(), scale, scale, cv::INTER_AREA);
    }
    detector_->setInputSize(input.size());

    cv::Mat rows;
    detector_->detect(input, rows);

    const auto toImage = static_cast<float>(1.0 / scale);
    std::vector<FaceDetection> faces;
    faces.reserve(static_cast<std::size_t>(rows.rows));
    for (int row = 0; row < rows.rows; ++row)
    {
        const auto* face = rows.ptr<float>(row);
        FaceDetection detection{
            .box = cv::Rect2f(
                face[0] * toImage, face[1] * toImage, face[2] * toImage, face[3] * toImage
            ),
            .leftEye = {},
            .rightEye = {},
        };
        for (std::size_t index = 0; index < detection.landmarks.size(); ++index)
        {
            const auto column = kLandmarksColumn + (static_cast<std::ptrdiff_t>(index) * 2);
            detection.landmarks.at(index) = {face[column] * toImage, face[column + 1] * toImage};
        }
        detection.leftEye = detection.landmarks.at(0);
        detection.rightEye = detection.landmarks.at(1);
        if (detection.leftEye.x > detection.rightEye.x)
        {
            std::swap(detection.leftEye, detection.rightEye);
        }
        faces.push_back(detection);
    }
    return faces;
}
