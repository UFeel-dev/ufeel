#include "Emotions/Inference/InferencePipeline.hpp"

#include "Emotions/EmotionResult.hpp"
#include "Emotions/Inference/FaceCrop.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/dnn/dnn.hpp"

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

auto values(
    const cv::Mat& output
) -> std::vector<float>
{
    const auto* first = output.ptr<float>();
    return {first, first + output.total()};
}

auto normalizedBox(
    const cv::Rect2f& box, const cv::Size& size
) -> cv::Rect2f
{
    const cv::Rect2f frame(
        0.0F, 0.0F, static_cast<float>(size.width), static_cast<float>(size.height)
    );
    const cv::Rect2f visible = box & frame;
    return {
        visible.x / frame.width,
        visible.y / frame.height,
        visible.width / frame.width,
        visible.height / frame.height,
    };
}

} // namespace

InferencePipeline::InferencePipeline(
    const cv::dnn::Net& net,
    FaceCrop faceCrop,
    int inputSize,
    std::size_t classCount,
    InferenceOutputs outputs
)
    : net_(net)
    , faceCrop_(std::move(faceCrop))
    , inputSize_(inputSize)
    , classCount_(classCount)
    , outputs_(std::move(outputs))
{
    if (net_.empty())
    {
        throw std::runtime_error("Emotion model is empty");
    }

    outputNames_.push_back(outputs_.probabilities);
    if (!outputs_.features.empty())
    {
        outputNames_.push_back(outputs_.features);
    }
    if (!outputs_.affect.empty())
    {
        outputNames_.push_back(outputs_.affect);
    }
}

auto InferencePipeline::predict(
    const cv::Mat& image
) -> std::optional<EmotionPrediction>
{
    const auto face = faceCrop_.crop(image);
    if (!face)
    {
        return std::nullopt;
    }

    net_.setInput(
        cv::dnn::blobFromImage(
            face->image, 1.0, cv::Size(inputSize_, inputSize_), cv::Scalar(), true, false
        )
    );
    std::vector<cv::Mat> outputs;
    net_.forward(outputs, outputNames_);

    if (outputs.size() != outputNames_.size() || outputs.front().total() != classCount_)
    {
        throw std::runtime_error("Emotion model output does not match its classes");
    }
    EmotionPrediction prediction{
        .probabilities = values(outputs.front()),
        .features = {},
        .affect = std::nullopt,
        .faceBox = normalizedBox(face->box, image.size()),
    };

    if (!outputs_.features.empty())
    {
        const auto& features = outputs.at(1);
        if (features.total() != outputs_.featureSize)
        {
            throw std::runtime_error("Emotion model features do not match their declared size");
        }
        prediction.features = values(features);
    }
    if (!outputs_.affect.empty())
    {
        const auto affect = values(outputs.back());
        if (affect.size() != 2)
        {
            throw std::runtime_error("Emotion model affect must hold valence and arousal");
        }
        prediction.affect = Affect{
            .valence = affect.front(), .arousal = affect.back(), .source = AffectSource::Model};
    }
    return prediction;
}

void InferencePipeline::follow(
    const std::optional<cv::Rect2f>& face
)
{
    faceCrop_.follow(face);
}
