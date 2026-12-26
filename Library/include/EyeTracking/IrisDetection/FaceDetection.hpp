#ifndef EYETRACKING_IRISDETECTION_FACEDETECTION_HPP
#define EYETRACKING_IRISDETECTION_FACEDETECTION_HPP

#include "DetectionPostProcess.hpp"
#include "Inference/ModelLoader.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <string>
#include <vector>

namespace my
{

struct FaceRegion
{
    cv::Point2f center;
    float size = 0.0F;
    float angle = 0.0F;

    [[nodiscard]] auto empty() const -> bool;
    [[nodiscard]] auto boundingRect() const -> cv::Rect;
    [[nodiscard]] auto imageToCrop(cv::Size outputSize) const -> cv::Mat;
};

/*
A model wrapper to use Mediapipe Face Detector.
This class is non-copyable.
*/
class FaceDetection : public my::ModelLoader
{
public:

    /*
    Users MUST provide the FOLDER contain face_detection_short.tflite, NOT THE FILE itself.
    */
    explicit FaceDetection(const std::string& modelDir);

    using my::ModelLoader::loadBytesToInput;
    using my::ModelLoader::loadImageToInput;
    using my::ModelLoader::loadOutput;

    /*
    Get access to original input image
    */
    [[nodiscard]] auto getOriginalImage() const -> cv::Mat;

    /*
    Get the regressor result (first output tensor).
    */
    [[nodiscard]] auto getFaceRegressor() const -> std::vector<float>;

    /*
    Get the classificator result (second output tensor).
    */
    [[nodiscard]] auto getFaceClassificator() const -> std::vector<float>;

    /*
    Get the position of the HIGHEST CONFIDENT face
    (Note: the position is relative to the image passed to InputTensor(0))
    */
    [[nodiscard]] virtual auto getFaceRoi() const -> cv::Rect;

    [[nodiscard]] auto getFaceRegion() const -> FaceRegion;

    /*
    Override function from ModelLoader.
    (Note: index does not matter, the model always load to InputTensor(0))
    */
    void loadImageToInput(const cv::Mat& inputImage, int index) override;

    /*
    Override function from ModelLoader.
    Can only run when all input tensors have been loaded.
    */
    void runInference() override;

protected:

    [[nodiscard]] virtual auto
    detectFace(const std::vector<float>& regressor, const std::vector<float>& classificator) const
        -> Detection;

private:

    /*
    Convert Detection box back to original size
    */
    [[nodiscard]] auto calculateRegionFromDetection(const Detection& detection) const -> FaceRegion;

    /*
    Help getting Region of Interest from model outputs
    */
    DetectionPostProcess postProcessor_;

    /*
    Save some informations
    */
    cv::Mat originImage_;
    FaceRegion region_;
    float letterboxScale_ = 1.0F;
    cv::Point2f letterboxPadding_;
    cv::Size2f inputSize_;
};

} // namespace my
#endif // EYETRACKING_IRISDETECTION_FACEDETECTION_HPP
