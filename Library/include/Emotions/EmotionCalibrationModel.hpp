#ifndef EMOTIONS_EMOTIONCALIBRATIONMODEL_HPP
#define EMOTIONS_EMOTIONCALIBRATIONMODEL_HPP

#include "opencv2/core/mat.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

inline constexpr std::size_t EMOTION_CALIBRATION_MINIMUM_SAMPLES_PER_TARGET = 20;
inline constexpr std::size_t EMOTION_CALIBRATION_MAXIMUM_SAMPLES_PER_TARGET = 80;

struct EmotionCalibrationTarget
{
    std::string emotion;
    std::vector<std::vector<float>> samples;
};

enum class EmotionCalibrationFailureReason : std::uint8_t
{
    None,
    NotCalibrating,
    UnsupportedModel,
    MissingEmotions,
    InsufficientSamples,
    SolveFailed,
    IndistinctExpressions,
};

[[nodiscard]] auto emotionCalibrationFailureReasonToString(EmotionCalibrationFailureReason reason)
    -> const char*;

struct EmotionCalibrationProgress
{
    std::uint32_t targetsWithEnoughSamples = 0;
    std::uint32_t targetCount = 0;
    std::uint32_t samplesForCurrentTarget = 0;
    std::uint32_t requiredSamplesPerTarget = 0;
};

struct EmotionCalibrationDiagnostics
{
    EmotionCalibrationFailureReason failureReason = EmotionCalibrationFailureReason::None;
    std::size_t targetCount = 0;
    std::size_t targetsWithEnoughSamples = 0;
    std::size_t minimumSamples = 0;
    std::size_t maximumSamples = 0;
    double meanAccuracy = 0.0;
    std::optional<std::size_t> weakestTarget;
    double weakestTargetAccuracy = 0.0;
};

class EmotionCalibrationModel
{
public:

    [[nodiscard]] static auto
    fit(const std::vector<std::string>& classes,
        const std::vector<EmotionCalibrationTarget>& targets,
        std::size_t featureSize,
        const std::string& modelId,
        EmotionCalibrationDiagnostics* diagnostics = nullptr)
        -> std::optional<EmotionCalibrationModel>;

    [[nodiscard]] auto probabilities(const std::vector<float>& features) const
        -> std::vector<float>;
    [[nodiscard]] auto activationThreshold() const -> float;
    [[nodiscard]] auto isValid() const -> bool;

    [[nodiscard]] auto save(const std::string& path) const -> bool;
    [[nodiscard]] auto load(
        const std::string& path,
        const std::vector<std::string>& classes,
        std::size_t featureSize,
        const std::string& modelId
    ) -> bool;

private:

    std::vector<std::string> classes_;
    std::string modelId_;
    cv::Mat weights_;
    double temperature_ = 1.0;
    double activationThreshold_ = 0.0;
};

#endif // EMOTIONS_EMOTIONCALIBRATIONMODEL_HPP
