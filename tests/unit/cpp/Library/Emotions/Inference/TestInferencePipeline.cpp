#include "Emotions/EmotionModelSpec.hpp"
#include "Emotions/Inference/FaceCrop.hpp"
#include "Emotions/Inference/FaceDetector.hpp"
#include "Emotions/Inference/InferencePipeline.hpp"
#include "Library/Emotions/EmotionTestPaths.hpp"
#include "Library/TestSupport/Fixtures.hpp"
#include "opencv2/dnn/dnn.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <gtest/gtest.h>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{

auto bundledOutputs() -> InferenceOutputs
{
    const auto spec = loadEmotionModelSpec(emotionModelSpecPath());
    return {
        .probabilities = spec.probabilitiesOutput,
        .features = spec.features ? spec.features->name : std::string(),
        .featureSize = spec.features ? spec.features->size : 0,
        .affect = {},
    };
}

auto createPipeline(
    std::size_t classCount, InferenceOutputs outputs = bundledOutputs()
) -> InferencePipeline
{
    const auto spec = loadEmotionModelSpec(emotionModelSpecPath());
    return {
        cv::dnn::readNetFromONNX(spec.modelPath.string()),
        FaceCrop(
            FaceDetector(spec.faceDetector.modelPath.string(), spec.faceDetector.scoreThreshold),
            spec.inputSize,
            spec.faceCrop
        ),
        spec.inputSize,
        classCount,
        std::move(outputs),
    };
}

auto bundledClassCount() -> std::size_t
{
    return loadEmotionModelSpec(emotionModelSpecPath()).classes.size();
}

} // namespace

TEST(
    InferencePipelineTest, ReturnsAProbabilityDistributionOverTheModelClasses
)
{
    auto pipeline = createPipeline(bundledClassCount());

    const auto prediction = pipeline.predict(loadFaceFrame());
    if (!prediction)
    {
        FAIL() << "no face was found in the face fixture";
    }

    const auto& probabilities = prediction->probabilities;
    ASSERT_EQ(probabilities.size(), bundledClassCount());
    for (const auto probability : probabilities)
    {
        EXPECT_TRUE(std::isfinite(probability));
        EXPECT_GE(probability, 0.0F);
        EXPECT_LE(probability, 1.0F);
    }
    EXPECT_NEAR(std::accumulate(probabilities.begin(), probabilities.end(), 0.0F), 1.0F, 1e-4);
}

TEST(
    InferencePipelineTest, ReturnsTheFeaturesOfTheLastLayerWhenTheModelDeclaresThem
)
{
    const auto outputs = bundledOutputs();
    ASSERT_FALSE(outputs.features.empty()) << "the bundled model must export its features";
    auto pipeline = createPipeline(bundledClassCount(), outputs);

    const auto prediction = pipeline.predict(loadFaceFrame());

    ASSERT_TRUE(prediction.has_value());
    ASSERT_EQ(prediction.value().features.size(), outputs.featureSize);
    EXPECT_TRUE(std::ranges::all_of(prediction.value().features, [](float value) -> bool {
        return std::isfinite(value);
    }));
}

TEST(
    InferencePipelineTest, ReadsTheProbabilitiesByNameWithoutAskingForFeatures
)
{
    auto pipeline = createPipeline(bundledClassCount(), {.probabilities = "probs"});

    const auto prediction = pipeline.predict(loadFaceFrame());

    ASSERT_TRUE(prediction.has_value());
    EXPECT_EQ(prediction.value().probabilities.size(), bundledClassCount());
    EXPECT_TRUE(prediction.value().features.empty());
}

TEST(
    InferencePipelineTest, RejectsFeaturesOfAnotherSize
)
{
    auto outputs = bundledOutputs();
    outputs.featureSize += 1;
    auto pipeline = createPipeline(bundledClassCount(), outputs);

    EXPECT_THROW(static_cast<void>(pipeline.predict(loadFaceFrame())), std::runtime_error);
}

TEST(
    InferencePipelineTest, RejectsAnAffectThatIsNotAPair
)
{
    auto pipeline =
        createPipeline(bundledClassCount(), {.probabilities = "probs", .affect = "features"});

    EXPECT_THROW(static_cast<void>(pipeline.predict(loadFaceFrame())), std::runtime_error);
}

TEST(
    InferencePipelineTest, ReturnsNothingWithoutAFace
)
{
    auto pipeline = createPipeline(bundledClassCount());

    EXPECT_FALSE(pipeline.predict(makeBlankFrame()).has_value());
}

TEST(
    InferencePipelineTest, RejectsAModelWhoseOutputDoesNotMatchTheClasses
)
{
    auto pipeline = createPipeline(bundledClassCount() + 1);

    EXPECT_THROW(static_cast<void>(pipeline.predict(loadFaceFrame())), std::runtime_error);
}

TEST(
    InferencePipelineTest, RejectsAnEmptyNetwork
)
{
    EXPECT_THROW(
        InferencePipeline(
            cv::dnn::Net(),
            FaceCrop(FaceDetector(emotionFaceDetectorModelPath().string()), 32),
            32,
            7,
            bundledOutputs()
        ),
        std::runtime_error
    );
}
