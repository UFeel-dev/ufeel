#include "Evaluation.hpp"

#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "Recording.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr double REACTION_TIME = 0.8;
constexpr double RESPONSE_DISTANCE = 0.2;

struct Estimate
{
    double time = 0.0;
    std::string phase;
    cv::Point2d target;
    EyeTrackingResult result;
};

struct Totals
{
    std::vector<double> errors;
    double squaredDeviation = 0.0;
    std::size_t rightZone = 0;
    std::size_t rightDirection = 0;
    std::size_t frames = 0;
    std::vector<double> responses;
};

[[nodiscard]] auto positionOf(
    const EyeTrackingResult& result
) -> cv::Point2d
{
    return {result.x, result.y};
}

[[nodiscard]] auto bandOf(
    double coordinate
) -> int
{
    return std::clamp(static_cast<int>(coordinate * 3.0), 0, 2);
}

[[nodiscard]] auto directionOf(
    cv::Point2d target
) -> std::uint32_t
{
    constexpr std::array<std::uint32_t, 3> horizontal{EyeTrackingLeft, 0, EyeTrackingRight};
    constexpr std::array<std::uint32_t, 3> vertical{EyeTrackingUp, 0, EyeTrackingDown};
    auto const flags = horizontal.at(static_cast<std::size_t>(bandOf(target.x))) |
                       vertical.at(static_cast<std::size_t>(bandOf(target.y)));
    return flags == 0 ? EyeTrackingCenter : flags;
}

[[nodiscard]] auto degreesBetween(
    cv::Point2d a, cv::Point2d b, const RecordedScreen& screen
) -> double
{
    double const distance = std::hypot((a.x - b.x) * screen.width, (a.y - b.y) * screen.height);
    return std::atan(distance / screen.distance) * 180.0 / std::numbers::pi;
}

[[nodiscard]] auto median(
    std::vector<double> values
) -> double
{
    if (values.empty())
    {
        return std::nan("");
    }
    auto const middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::ranges::nth_element(values, middle);
    return *middle;
}

void addFixation(
    Totals& totals,
    std::span<const Estimate> fixation,
    const RecordedScreen& screen,
    cv::Point2d previousPosition
)
{
    bool const moving = fixation.front().phase == PHASE_PURSUIT;
    double const start = fixation.front().time;
    std::vector<Estimate> valid;
    for (auto const& estimate : fixation)
    {
        if (!moving && estimate.time - start < REACTION_TIME)
        {
            continue;
        }
        ++totals.frames;
        totals.rightDirection +=
            estimate.result.directions == directionOf(estimate.target) ? 1U : 0U;
        if (estimate.result.status != EyeTrackingStatus::Valid)
        {
            continue;
        }
        valid.push_back(estimate);
        auto const position = positionOf(estimate.result);
        totals.errors.push_back(degreesBetween(position, estimate.target, screen));
        totals.rightZone += bandOf(position.x) == bandOf(estimate.target.x) &&
                                    bandOf(position.y) == bandOf(estimate.target.y)
                                ? 1U
                                : 0U;
    }
    if (moving || valid.empty())
    {
        return;
    }

    cv::Point2d center;
    for (auto const& estimate : valid)
    {
        center += positionOf(estimate.result);
    }
    center *= 1.0 / static_cast<double>(valid.size());
    for (auto const& estimate : valid)
    {
        double const deviation = degreesBetween(positionOf(estimate.result), center, screen);
        totals.squaredDeviation += deviation * deviation;
    }

    double const step = cv::norm(center - previousPosition);
    auto const arrived = std::ranges::find_if(fixation, [&](const Estimate& estimate) -> bool {
        return estimate.result.status == EyeTrackingStatus::Valid &&
               cv::norm(positionOf(estimate.result) - center) < RESPONSE_DISTANCE * step;
    });
    if (step > RESPONSE_DISTANCE && arrived != fixation.end())
    {
        totals.responses.push_back(arrived->time - start);
    }
}

[[nodiscard]] auto reportOf(
    const std::string& phase, const Totals& totals
) -> PhaseReport
{
    auto const share = [](std::size_t count, std::size_t total) -> double {
        return total == 0 ? std::nan("") : static_cast<double>(count) / static_cast<double>(total);
    };
    double sum = 0.0;
    for (double const error : totals.errors)
    {
        sum += error;
    }
    auto const valid = static_cast<double>(totals.errors.size());
    return {
        .phase = phase,
        .meanError = sum / valid,
        .medianError = median(totals.errors),
        .jitter = std::sqrt(totals.squaredDeviation / valid),
        .zoneAccuracy = share(totals.rightZone, totals.errors.size()),
        .directionAccuracy = share(totals.rightDirection, totals.frames),
        .lost = 1.0 - share(totals.errors.size(), totals.frames),
        .responseTime = median(totals.responses),
    };
}

[[nodiscard]] auto reportPhases(
    const std::vector<Estimate>& estimates, const RecordedScreen& screen
) -> std::vector<PhaseReport>
{
    std::vector<std::pair<std::string, Totals>> phases;
    cv::Point2d previousPosition(0.5, 0.5);
    for (auto first = estimates.begin(); first != estimates.end();)
    {
        auto const last =
            std::find_if(first, estimates.end(), [&first](const Estimate& estimate) -> bool {
                return estimate.phase != first->phase ||
                       (estimate.phase != PHASE_PURSUIT && estimate.target != first->target);
            });
        if (phases.empty() || phases.back().first != first->phase)
        {
            phases.emplace_back(first->phase, Totals{});
        }
        std::span const fixation(first, last);
        addFixation(phases.back().second, fixation, screen, previousPosition);
        previousPosition = positionOf(fixation.back().result);
        first = last;
    }

    std::vector<PhaseReport> reports;
    reports.reserve(phases.size());
    for (auto const& [phase, totals] : phases)
    {
        reports.push_back(reportOf(phase, totals));
    }
    return reports;
}

} // namespace

auto evaluate(
    EyeTrackingDetector& detector,
    const Recording& recording,
    CalibrationPhases calibration,
    const FrameSource& frameAt
) -> EvaluationReport
{
    EvaluationReport report;
    std::vector<Estimate> estimates;
    bool calibrating = calibration != CalibrationPhases::None;
    if (calibrating)
    {
        detector.beginCalibration();
    }
    EyeTrackingDetector::Clock::time_point const start{};
    auto const finish = [&]() -> void {
        calibrating = false;
        report.calibrated = detector.finishCalibration();
        auto const& diagnostics = detector.calibrationDiagnostics();
        report.calibrationError = diagnostics.meanCrossValidationError;
        if (!report.calibrated)
        {
            report.calibrationFailure =
                eyeTrackingCalibrationFailureReasonToString(diagnostics.failureReason);
        }
    };

    for (std::size_t index = 0; index < recording.frames.size(); ++index)
    {
        auto const& frame = recording.frames.at(index);
        auto const now = start + std::chrono::duration_cast<EyeTrackingDetector::Clock::duration>(
                                     std::chrono::duration<double>(1.0 + frame.time)
                                 );
        bool const calibrationPhase = frame.phase == PHASE_CALIBRATE || frame.phase == PHASE_SWEEP;
        bool const usedToCalibrate =
            frame.phase == PHASE_CALIBRATE ||
            (frame.phase == PHASE_SWEEP && calibration == CalibrationPhases::TargetsAndSweep);
        bool const pause = frame.phase == PHASE_PAUSE;
        if (calibrating && !calibrationPhase && !pause)
        {
            finish();
        }
        if (calibrating && usedToCalibrate)
        {
            static_cast<void>(detector.setCalibrationTarget(
                static_cast<float>(frame.target.x), static_cast<float>(frame.target.y), now
            ));
        }
        auto const image = frameAt(index);
        if (calibrating && !usedToCalibrate)
        {
            continue;
        }
        auto const result = detector.process(image, now);
        if (!calibrationPhase && !pause)
        {
            estimates.push_back(
                {.time = frame.time, .phase = frame.phase, .target = frame.target, .result = result}
            );
        }
    }
    if (calibrating)
    {
        finish();
    }
    report.phases = reportPhases(estimates, recording.screen);
    return report;
}
