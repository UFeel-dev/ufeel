#ifndef EMOTIONS_EMOTIONMODELSPEC_HPP
#define EMOTIONS_EMOTIONMODELSPEC_HPP

#include "EmotionResult.hpp"
#include "Inference/EmotionTracker.hpp"
#include "Inference/FaceCrop.hpp"
#include "Inference/FaceDetector.hpp"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct FaceDetectorSettings
{
    std::filesystem::path modelPath;
    float scoreThreshold = 0.8F;
    int maxSide = FaceDetector::kDefaultMaxSide;
};

struct EmotionFeatureOutput
{
    std::string name;
    std::size_t size = 0;
};

struct EmotionModelSpec
{
    std::filesystem::path modelPath;
    std::string modelId;
    std::vector<std::string> classes;
    int inputSize = 0;
    std::string probabilitiesOutput;
    std::optional<EmotionFeatureOutput> features;
    std::string affectOutput;
    std::vector<Affect> affectWeights;
    FaceDetectorSettings faceDetector;
    FaceCropSettings faceCrop;
    std::vector<float> thresholds;
    EmotionTrackerSettings tracker;
};

[[nodiscard]] auto loadEmotionModelSpec(const std::filesystem::path& path) -> EmotionModelSpec;

[[nodiscard]] auto supportsEmotionCalibration(const EmotionModelSpec& spec) -> bool;

#endif // EMOTIONS_EMOTIONMODELSPEC_HPP
