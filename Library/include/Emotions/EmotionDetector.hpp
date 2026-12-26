#ifndef EMOTIONS_EMOTIONDETECTOR_HPP
#define EMOTIONS_EMOTIONDETECTOR_HPP

#include "EmotionCalibrationModel.hpp"
#include "EmotionModelSpec.hpp"
#include "EmotionResult.hpp"
#include "Inference/AffectTracker.hpp"
#include "Inference/EmotionTracker.hpp"
#include "Utils/FrameChecker.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class InferencePipeline;
struct EmotionPrediction;

class EmotionDetector
{
public:

    using Clock = std::chrono::steady_clock;

    explicit EmotionDetector(const std::filesystem::path& modelDirectory);
    ~EmotionDetector();

    EmotionDetector(const EmotionDetector&) = delete;
    auto operator=(const EmotionDetector&) -> EmotionDetector& = delete;

    EmotionDetector(EmotionDetector&&) = delete;
    auto operator=(EmotionDetector&&) -> EmotionDetector& = delete;

    [[nodiscard]] auto process(const cv::Mat& image, Clock::time_point now = Clock::now())
        -> EmotionResult;
    [[nodiscard]] auto preview(const cv::Mat& image, Clock::time_point now = Clock::now())
        -> EmotionResult;

    /** Prefers the face at this place (normalized) while several are visible. */
    void follow(const std::optional<cv::Rect2f>& face);

    [[nodiscard]] auto classes() const -> const std::vector<std::string>&;

    [[nodiscard]] auto beginCalibration() -> bool;
    [[nodiscard]] auto
    setCalibrationTarget(std::string_view emotion, Clock::time_point now = Clock::now()) -> bool;
    [[nodiscard]] auto finishCalibration() -> bool;
    void cancelCalibration();
    void clearCalibration();
    [[nodiscard]] auto isCalibrated() const -> bool;
    [[nodiscard]] auto calibrationProgress() const -> EmotionCalibrationProgress;
    [[nodiscard]] auto calibrationDiagnostics() const -> const EmotionCalibrationDiagnostics&;
    [[nodiscard]] auto saveCalibrationProfile(const std::string& path) const -> bool;
    [[nodiscard]] auto loadCalibrationProfile(const std::string& path) -> bool;

private:

    [[nodiscard]] auto elapsedSinceLastUpdate(Clock::time_point now) const
        -> std::chrono::duration<double>;
    struct Trackers
    {
        EmotionTracker emotions;
        AffectTracker affect;

        void reset();
    };

    [[nodiscard]] auto track(
        const std::optional<EmotionPrediction>& prediction,
        Trackers& trackers,
        std::chrono::duration<double> elapsed
    ) const -> EmotionResult;
    [[nodiscard]] auto
    affect(const EmotionPrediction& prediction, const std::vector<float>& probabilities) const
        -> std::optional<Affect>;
    void collectCalibrationSample(
        const std::optional<EmotionPrediction>& prediction, Clock::time_point now
    );
    void useCalibrationModel(std::optional<EmotionCalibrationModel> model);

    EmotionModelSpec spec_;
    std::unique_ptr<InferencePipeline> pipeline_;
    Trackers trackers_;
    std::optional<Clock::time_point> lastUpdate_;

    bool calibrationActive_ = false;
    std::vector<EmotionCalibrationTarget> calibrationTargets_;
    std::optional<std::size_t> calibrationTargetIndex_;
    std::optional<Clock::time_point> calibrationTargetSetAt_;
    std::optional<Clock::time_point> lastCalibrationSampleAt_;
    std::optional<EmotionCalibrationModel> calibrationModel_;
    EmotionCalibrationDiagnostics lastCalibrationDiagnostics_{};

    FrameChecker<EmotionResult> frameChecker_;
};

#endif // EMOTIONS_EMOTIONDETECTOR_HPP
