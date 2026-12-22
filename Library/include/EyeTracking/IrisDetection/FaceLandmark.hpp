#ifndef EYETRACKING_IRISDETECTION_FACELANDMARK_HPP
#define EYETRACKING_IRISDETECTION_FACELANDMARK_HPP

#include "FaceDetection.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/types.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace my
{

/*
A model wrapper to use Mediapipe Face Detector.
It also includes the detection phase.
This class is non-copyable.
*/
class FaceLandmark : public my::FaceDetection
{
public:

    /*
    Users MUST provide the FOLDER contain BOTH the face_detection_short.tflite
    and face_landmark.tflite,
    */
    explicit FaceLandmark(const std::string& modelPath);

    using my::FaceDetection::loadBytesToInput;
    using my::FaceDetection::loadImageToInput;
    using my::FaceDetection::loadOutput;

    /*
    Override function from ModelLoader
    */
    void runInference() override;

    [[nodiscard]] auto getFaceRoi() const -> cv::Rect override;

    /*
    Get a landmark from output (index must be in range 0-467)
    The position is relative to the input image at InputTensor(0)
    */
    [[nodiscard]] virtual auto getFaceLandmarkAt(int index) const -> cv::Point;

    /*
    Get a face landmark in image-space x/y and image-scaled model-space depth.
    */
    [[nodiscard]] virtual auto getFaceLandmark3DAt(int index) const -> cv::Point3f;

    /*
    Get all landmarks from output.
    The positions is relative to the input image at InputTensor(0)
    */
    [[nodiscard]] virtual auto getAllFaceLandmarks() const -> std::vector<cv::Point>;

    /*
    Get all landmarks from output, which is a vector of length 468 * 3 * 4 (although the first
    468 * 3 are enough). (Note: index does not matter, it always load from OutputTensor(0)) Each
    landmark is represented by x, y, z(depth), which are raw outputs from Mediapipe Face
    Landmark model. If you want to get relative position to input image, use
    getAllFaceLandmarks() or getFaceLandmarkAt()
    */
    [[nodiscard]] auto loadOutput(int index) const -> std::vector<float> override;

    [[nodiscard]] auto getFacePresence() const -> float;

    void resetTracking();

    /*
    Prefer the face at this place (normalized to the image) while several are visible
    */
    void follow(const std::optional<cv::Rect2f>& face);

protected:

    FaceLandmark(const std::string& modelPath, std::unique_ptr<my::ModelLoader> landmarkModel);

private:

    [[nodiscard]] auto runLandmarks(const FaceRegion& region) -> bool;
    [[nodiscard]] auto regionFromLandmarks() const -> FaceRegion;
    [[nodiscard]] auto followedRegion() const -> FaceRegion;
    [[nodiscard]] auto runLandmarksTwice(const FaceRegion& region) -> bool;

    std::unique_ptr<my::ModelLoader> landmarkModel_;
    std::vector<cv::Point3f> landmarks_;
    std::optional<FaceRegion> trackedRegion_;
    std::optional<cv::Rect2f> followed_;
    bool followedChanged_ = false;
    float presence_ = 0.0F;
};

} // namespace my

#endif // EYETRACKING_IRISDETECTION_FACELANDMARK_HPP
