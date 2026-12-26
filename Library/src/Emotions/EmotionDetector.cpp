#include "Emotions/EmotionDetector.hpp"

#include "Emotions/EmotionCalibrationModel.hpp"
#include "Emotions/EmotionModelSpec.hpp"
#include "Emotions/EmotionResult.hpp"
#include "Emotions/Inference/AffectTracker.hpp"
#include "Emotions/Inference/EmotionTracker.hpp"
#include "Emotions/Inference/FaceCrop.hpp"
#include "Emotions/Inference/FaceDetector.hpp"
#include "Emotions/Inference/InferencePipeline.hpp"
#include "Utils/FrameFormat.hpp"
#include "Utils/Utf8Path.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/dnn/dnn.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr auto CALIBRATION_SETTLE_TIME = std::chrono::milliseconds(1000);
constexpr auto CALIBRATION_SAMPLE_INTERVAL = std::chrono::milliseconds(125);

auto featureSize(
    const EmotionModelSpec& spec
) -> std::size_t
{
    return spec.features ? spec.features->size : 0;
}

auto createPipeline(
    const EmotionModelSpec& spec
) -> std::unique_ptr<InferencePipeline>
{
    FaceCrop faceCrop(
        FaceDetector(
            narrowPath(spec.faceDetector.modelPath),
            spec.faceDetector.scoreThreshold,
            spec.faceDetector.maxSide
        ),
        spec.inputSize,
        spec.faceCrop
    );
    return std::make_unique<InferencePipeline>(
        cv::dnn::readNetFromONNX(narrowPath(spec.modelPath)),
        std::move(faceCrop),
        spec.inputSize,
        spec.classes.size(),
        InferenceOutputs{
            .probabilities = spec.probabilitiesOutput,
            .features = spec.features ? spec.features->name : std::string(),
            .featureSize = featureSize(spec),
            .affect = spec.affectOutput,
        }
    );
}

} // namespace

EmotionDetector::EmotionDetector(
    const std::filesystem::path& modelDirectory
)
    : spec_(loadEmotionModelSpec(modelDirectory / "Emotions" / "emotion_model.json"))
    , pipeline_(createPipeline(spec_))
    , trackers_{
          .emotions = {spec_.classes, spec_.thresholds, spec_.tracker},
          .affect = AffectTracker(spec_.tracker),
      }
{
}

EmotionDetector::~EmotionDetector() = default;

void EmotionDetector::Trackers::reset()
{
    emotions.reset();
    affect.reset();
}

auto EmotionDetector::classes() const -> const std::vector<std::string>&
{
    return spec_.classes;
}

void EmotionDetector::follow(
    const std::optional<cv::Rect2f>& face
)
{
    pipeline_->follow(face);
}

auto EmotionDetector::process(
    const cv::Mat& image, Clock::time_point now
) -> EmotionResult
{
    if (frameChecker_.isFrameIdentical(image))
    {
        return frameChecker_.getResult();
    }

    const auto prediction = pipeline_->predict(toBgr(image));
    const auto elapsed = elapsedSinceLastUpdate(now);
    lastUpdate_ = now;
    if (calibrationActive_)
    {
        collectCalibrationSample(prediction, now);
    }

    const auto result = track(prediction, trackers_, elapsed);
    frameChecker_.setFrame(image);
    frameChecker_.setResult(result);
    return result;
}

auto EmotionDetector::preview(
    const cv::Mat& image, Clock::time_point now
) -> EmotionResult
{
    const auto prediction = pipeline_->predict(toBgr(image));
    auto trackers = trackers_;
    return track(prediction, trackers, elapsedSinceLastUpdate(now));
}

auto EmotionDetector::elapsedSinceLastUpdate(
    Clock::time_point now
) const -> std::chrono::duration<double>
{
    return lastUpdate_ ? std::chrono::duration<double>(now - *lastUpdate_)
                       : std::chrono::duration<double>::zero();
}

auto EmotionDetector::track(
    const std::optional<EmotionPrediction>& prediction,
    Trackers& trackers,
    std::chrono::duration<double> elapsed
) const -> EmotionResult
{
    EmotionResult result;
    if (prediction)
    {
        const auto& box = prediction->faceBox;
        result.face =
            EmotionFaceBox{.x = box.x, .y = box.y, .width = box.width, .height = box.height};
    }
    if (calibrationActive_)
    {
        result.status = prediction ? EmotionStatus::Calibrating : EmotionStatus::FaceUnavailable;
        return result;
    }

    std::optional<std::vector<float>> probabilities;
    if (prediction)
    {
        probabilities = calibrationModel_ ? calibrationModel_->probabilities(prediction->features)
                                          : prediction->probabilities;
        const auto count = std::min(probabilities->size(), spec_.classes.size());
        for (std::size_t index = 0; index < count; ++index)
        {
            result.scores.emplace(spec_.classes.at(index), probabilities->at(index));
        }
    }
    result.emotions = trackers.emotions.update(probabilities, elapsed);
    result.affect = trackers.affect.update(
        prediction ? affect(*prediction, *probabilities) : std::nullopt, elapsed
    );
    if (!probabilities)
    {
        result.status = EmotionStatus::FaceUnavailable;
    }
    else
    {
        result.status = result.emotions.empty() ? EmotionStatus::NoEmotion : EmotionStatus::Valid;
    }
    return result;
}

auto EmotionDetector::affect(
    const EmotionPrediction& prediction, const std::vector<float>& probabilities
) const -> std::optional<Affect>
{
    if (spec_.affectWeights.empty() || (prediction.affect && !calibrationModel_))
    {
        return prediction.affect;
    }
    const auto derived = affectFromProbabilities(probabilities, spec_.affectWeights);
    if (!prediction.affect)
    {
        return derived;
    }
    return withCalibration(
        *prediction.affect,
        affectFromProbabilities(prediction.probabilities, spec_.affectWeights),
        derived
    );
}

auto EmotionDetector::beginCalibration() -> bool
{
    lastCalibrationDiagnostics_ = {};
    if (!supportsEmotionCalibration(spec_))
    {
        lastCalibrationDiagnostics_.failureReason =
            EmotionCalibrationFailureReason::UnsupportedModel;
        return false;
    }

    calibrationTargets_.clear();
    calibrationTargetIndex_.reset();
    calibrationTargetSetAt_.reset();
    lastCalibrationSampleAt_.reset();
    calibrationActive_ = true;
    trackers_.reset();
    frameChecker_.setFrame(cv::Mat());
    return true;
}

auto EmotionDetector::setCalibrationTarget(
    std::string_view emotion, Clock::time_point now
) -> bool
{
    const auto known =
        std::ranges::find_if(spec_.classes, [emotion](const std::string& name) -> bool {
            return std::ranges::equal(name, emotion, [](char left, char right) -> bool {
                return std::tolower(static_cast<unsigned char>(left)) ==
                       std::tolower(static_cast<unsigned char>(right));
            });
        });
    if (!calibrationActive_ || known == spec_.classes.end())
    {
        return false;
    }

    auto target = std::ranges::find_if(
        calibrationTargets_, [&known](const EmotionCalibrationTarget& candidate) -> bool {
            return candidate.emotion == *known;
        }
    );
    if (target == calibrationTargets_.end())
    {
        calibrationTargets_.push_back({.emotion = *known, .samples = {}});
        target = std::prev(calibrationTargets_.end());
    }

    const auto index = static_cast<std::size_t>(std::distance(calibrationTargets_.begin(), target));
    if (calibrationTargetIndex_ != index)
    {
        calibrationTargetIndex_ = index;
        calibrationTargetSetAt_ = now;
        lastCalibrationSampleAt_.reset();
    }
    return true;
}

auto EmotionDetector::finishCalibration() -> bool
{
    if (!calibrationActive_)
    {
        lastCalibrationDiagnostics_ = {};
        lastCalibrationDiagnostics_.failureReason = EmotionCalibrationFailureReason::NotCalibrating;
        return false;
    }

    auto model = EmotionCalibrationModel::fit(
        spec_.classes,
        calibrationTargets_,
        featureSize(spec_),
        spec_.modelId,
        &lastCalibrationDiagnostics_
    );
    cancelCalibration();
    if (!model)
    {
        return false;
    }

    useCalibrationModel(std::move(model));
    return true;
}

void EmotionDetector::cancelCalibration()
{
    calibrationActive_ = false;
    calibrationTargets_.clear();
    calibrationTargetIndex_.reset();
    calibrationTargetSetAt_.reset();
    lastCalibrationSampleAt_.reset();
    trackers_.reset();
    frameChecker_.setFrame(cv::Mat());
}

void EmotionDetector::clearCalibration()
{
    useCalibrationModel(std::nullopt);
}

auto EmotionDetector::isCalibrated() const -> bool
{
    return calibrationModel_.has_value();
}

auto EmotionDetector::calibrationProgress() const -> EmotionCalibrationProgress
{
    EmotionCalibrationProgress progress{
        .targetsWithEnoughSamples = 0,
        .targetCount = static_cast<std::uint32_t>(spec_.classes.size()),
        .samplesForCurrentTarget = 0,
        .requiredSamplesPerTarget =
            static_cast<std::uint32_t>(EMOTION_CALIBRATION_MINIMUM_SAMPLES_PER_TARGET),
    };
    for (const auto& target : calibrationTargets_)
    {
        if (target.samples.size() >= EMOTION_CALIBRATION_MINIMUM_SAMPLES_PER_TARGET)
        {
            ++progress.targetsWithEnoughSamples;
        }
    }
    if (calibrationTargetIndex_)
    {
        progress.samplesForCurrentTarget = static_cast<std::uint32_t>(
            calibrationTargets_.at(*calibrationTargetIndex_).samples.size()
        );
    }
    return progress;
}

auto EmotionDetector::calibrationDiagnostics() const -> const EmotionCalibrationDiagnostics&
{
    return lastCalibrationDiagnostics_;
}

auto EmotionDetector::saveCalibrationProfile(
    const std::string& path
) const -> bool
{
    return calibrationModel_ && calibrationModel_->save(path);
}

auto EmotionDetector::loadCalibrationProfile(
    const std::string& path
) -> bool
{
    EmotionCalibrationModel model;
    if (!model.load(path, spec_.classes, featureSize(spec_), spec_.modelId))
    {
        return false;
    }

    cancelCalibration();
    lastCalibrationDiagnostics_ = {};
    useCalibrationModel(std::move(model));
    return true;
}

void EmotionDetector::collectCalibrationSample(
    const std::optional<EmotionPrediction>& prediction, Clock::time_point now
)
{
    if (!prediction || prediction->features.empty() || !calibrationTargetIndex_ ||
        !calibrationTargetSetAt_ || now - *calibrationTargetSetAt_ < CALIBRATION_SETTLE_TIME ||
        (lastCalibrationSampleAt_ && now - *lastCalibrationSampleAt_ < CALIBRATION_SAMPLE_INTERVAL))
    {
        return;
    }

    auto& samples = calibrationTargets_.at(*calibrationTargetIndex_).samples;
    if (samples.size() < EMOTION_CALIBRATION_MAXIMUM_SAMPLES_PER_TARGET)
    {
        samples.push_back(prediction->features);
        lastCalibrationSampleAt_ = now;
    }
}

void EmotionDetector::useCalibrationModel(
    std::optional<EmotionCalibrationModel> model
)
{
    calibrationModel_ = std::move(model);
    trackers_.affect.reset();
    trackers_.emotions = EmotionTracker(
        spec_.classes,
        calibrationModel_
            ? std::vector<float>(spec_.classes.size(), calibrationModel_->activationThreshold())
            : spec_.thresholds,
        spec_.tracker
    );
    frameChecker_.setFrame(cv::Mat());
}
