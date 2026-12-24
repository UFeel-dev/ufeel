#ifndef EMOTIONS_INFERENCE_INFERENCEPIPELINE_HPP
#define EMOTIONS_INFERENCE_INFERENCEPIPELINE_HPP

#include "Emotions/EmotionResult.hpp"
#include "FaceCrop.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/dnn/dnn.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

struct InferenceOutputs
{
    std::string probabilities;
    std::string features;
    std::size_t featureSize = 0;
    std::string affect;
};

struct EmotionPrediction
{
    std::vector<float> probabilities;
    std::vector<float> features;
    std::optional<Affect> affect;
    /** Normalized to the image (0..1). */
    cv::Rect2f faceBox;
};

class InferencePipeline
{
public:

    InferencePipeline(
        const cv::dnn::Net& net,
        FaceCrop faceCrop,
        int inputSize,
        std::size_t classCount,
        InferenceOutputs outputs
    );

    [[nodiscard]] auto predict(const cv::Mat& image) -> std::optional<EmotionPrediction>;
    void follow(const std::optional<cv::Rect2f>& face);

private:

    cv::dnn::Net net_;
    FaceCrop faceCrop_;
    int inputSize_;
    std::size_t classCount_;
    InferenceOutputs outputs_;
    std::vector<std::string> outputNames_;
};

#endif // EMOTIONS_INFERENCE_INFERENCEPIPELINE_HPP
