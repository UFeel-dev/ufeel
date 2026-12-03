#ifndef EYETRACKING_EYETRACKINGCALIBRATIONMODEL_HPP
#define EYETRACKING_EYETRACKINGCALIBRATIONMODEL_HPP

#include "EyeTracking/EyeGazeDirection.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

inline constexpr std::size_t GAZE_MINIMUM_CALIBRATION_TARGETS = 9;
inline constexpr std::size_t GAZE_MINIMUM_SAMPLES_PER_TARGET = 15;
inline constexpr std::size_t GAZE_MAXIMUM_SAMPLES_PER_TARGET = 300;
inline constexpr std::size_t GAZE_MAXIMUM_CALIBRATION_TARGETS = 64;

struct EyeTrackingFeatures
{
    double eyeX = 0.0;
    double eyeY = 0.0;
    double headX = 0.0;
    double headY = 0.0;
    double rayX = 0.0;
    double rayY = 0.0;
    double scale = 0.0;
};

struct EyeTrackingCalibrationTarget
{
    cv::Point2f target;
    std::vector<EyeTrackingFeatures> samples;
};

enum class EyeTrackingCalibrationFailureReason : std::uint8_t
{
    None,
    NotCalibrating,
    TooFewValidTargets,
    InsufficientSamples,
    InsufficientHorizontalCoverage,
    InsufficientVerticalCoverage,
    InsufficientSpatialGridCoverage,
    RegressionFailed,
    CrossValidationMeanErrorExceeded,
    CrossValidationMaxErrorExceeded,
    InvalidCrossValidationResult,
};

struct EyeTrackingCalibrationProgress
{
    std::uint32_t targetsWithEnoughSamples = 0;
    std::uint32_t targetCount = 0;
    std::uint32_t samplesForCurrentTarget = 0;
    std::uint32_t requiredSamplesPerTarget = 0;
};

struct EyeTrackingCalibrationDiagnostics
{
    EyeTrackingCalibrationFailureReason failureReason = EyeTrackingCalibrationFailureReason::None;

    std::size_t inputTargetCount = 0;
    std::size_t targetsWithEnoughRawSamples = 0;
    std::size_t targetsWithEnoughRetainedSamples = 0;
    std::size_t validTargetCount = 0;

    std::size_t minimumRetainedSamples = 0;
    std::size_t maximumRetainedSamples = 0;

    double horizontalSpan = 0.0;
    double verticalSpan = 0.0;

    double meanCrossValidationError = 0.0;
    double maximumCrossValidationError = 0.0;
    std::size_t crossValidationTargetsEvaluated = 0;

    bool meanErrorExceeded = false;
    bool maximumErrorExceeded = false;

    std::size_t regressionFailures = 0;
    std::size_t invalidTargetCount = 0;
    std::size_t targetsWithInsufficientRawSamples = 0;
    std::size_t targetsWithInsufficientRetainedSamples = 0;
};

[[nodiscard]] auto
eyeTrackingCalibrationFailureReasonToString(EyeTrackingCalibrationFailureReason reason) -> const
    char*;

class EyeTrackingCalibrationModel
{
public:

    static constexpr std::size_t TERM_COUNT = 6;

    [[nodiscard]] static auto
    fit(const std::vector<EyeTrackingCalibrationTarget>& targets,
        EyeTrackingCalibrationDiagnostics* diagnostics = nullptr)
        -> std::optional<EyeTrackingCalibrationModel>;

    [[nodiscard]] auto predict(const EyeTrackingFeatures& features) const
        -> std::optional<cv::Point2f>;

    [[nodiscard]] auto isValid() const -> bool;
    [[nodiscard]] auto confidence() const -> float;
    [[nodiscard]] auto eyeGain() const -> const std::array<double, 2>&;
    [[nodiscard]] auto save(const std::string& path) const -> bool;
    [[nodiscard]] auto load(const std::string& path) -> bool;
    [[nodiscard]] auto gazeRange() const -> const std::optional<EyeGazeRange>&;
    void setGazeRange(const std::optional<EyeGazeRange>& range);

private:

    using Terms = std::array<double, TERM_COUNT>;

    struct TargetMean
    {
        cv::Point2d target;
        cv::Point2d plane;
    };

    [[nodiscard]] auto gazeAngle(const EyeTrackingFeatures& features) const -> cv::Point2d;
    [[nodiscard]] auto planePoint(const EyeTrackingFeatures& features) const
        -> std::optional<cv::Point2d>;
    [[nodiscard]] auto terms(cv::Point2d plane) const -> Terms;
    [[nodiscard]] auto mapPlane(cv::Point2d plane) const -> std::optional<cv::Point2f>;
    [[nodiscard]] auto fitMapping(const std::vector<TargetMean>& means) -> bool;
    [[nodiscard]] auto isUsable() const -> bool;

    double referenceScale_ = 0.0;
    std::array<double, 2> eyeGain_{1.0, 1.0};
    std::array<double, 2> planeMean_{};
    std::array<double, 2> planeSpread_{1.0, 1.0};
    std::array<Terms, 2> coefficients_{};
    double crossValidationError_ = 0.0;
    std::optional<EyeGazeRange> gazeRange_;
    bool valid_ = false;
};

#endif // EYETRACKING_EYETRACKINGCALIBRATIONMODEL_HPP
