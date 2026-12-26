#ifndef EVALUATION_HPP
#define EVALUATION_HPP

#include "EyeTracking/EyeTrackingDetector.hpp"
#include "Recording.hpp"
#include "opencv2/core/mat.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct PhaseReport
{
    std::string phase;
    double meanError = 0.0;
    double medianError = 0.0;
    double jitter = 0.0;
    double zoneAccuracy = 0.0;
    double directionAccuracy = 0.0;
    double lost = 0.0;
    double responseTime = 0.0;
};

struct EvaluationReport
{
    bool calibrated = false;
    std::string calibrationFailure;
    double calibrationError = 0.0;
    std::vector<PhaseReport> phases;
};

enum class CalibrationPhases : std::uint8_t
{
    None,
    Targets,
    TargetsAndSweep,
};

using FrameSource = std::function<cv::Mat(std::size_t)>;

[[nodiscard]] auto evaluate(
    EyeTrackingDetector& detector,
    const Recording& recording,
    CalibrationPhases calibration,
    const FrameSource& frameAt
) -> EvaluationReport;

#endif // EVALUATION_HPP
