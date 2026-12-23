#include "EyeTracking/EyeTrackingCalibrationModel.hpp"

#include "EyeTracking/EyeAnatomy.hpp"
#include "EyeTracking/EyeTrackingGeometry.hpp"
#include "Utils/ProfileFile.hpp"
#include "Utils/Utf8Path.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/base.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <istream>
#include <iterator>
#include <limits>
#include <numeric>
#include <optional>
#include <ostream>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr std::size_t MINIMUM_RETAINED_SAMPLES_PER_TARGET = 8;
constexpr double MEDIAN_DEVIATION_TO_STANDARD_DEVIATION = 1.4826;
constexpr double MAXIMUM_SAMPLE_DEVIATION = 3.0;
constexpr double MINIMUM_ANGLE_DEVIATION = 0.004;
constexpr double MAXIMUM_GAIN_SAMPLE_DEVIATION = 5.0;
constexpr double GAIN_PRIOR_WEIGHT = 0.5;
constexpr double MINIMUM_EYE_GAIN = 0.4;
constexpr double MAXIMUM_EYE_GAIN = 2.5;
constexpr std::size_t SPATIAL_GRID_BAND_COUNT = 3;
constexpr double MINIMUM_TARGET_SPAN = 0.3;
constexpr double MINIMUM_PLANE_SPREAD = 1.0e-4;
constexpr double MINIMUM_RAY_ROTATION = 1.0e-9;
constexpr double MINIMUM_PLANE_DEPTH = 0.05;
constexpr std::array<double, EyeTrackingCalibrationModel::TERM_COUNT> TERM_PENALTIES{
    1.0e-8,
    1.0e-3,
    1.0e-3,
    0.15,
    0.15,
    0.15,
};
constexpr double MAXIMUM_MEAN_CALIBRATION_ERROR = 0.4;
constexpr double MAXIMUM_TARGET_CALIBRATION_ERROR = 0.60;
constexpr double MAXIMUM_PROFILE_VALUE = 1.0e6;
constexpr std::string_view PROFILE_SIGNATURE = "UFEEL_GAZE_PROFILE";
constexpr std::uint32_t PROFILE_VERSION = 8;

[[nodiscard]] auto median(
    std::vector<double> values
) -> double
{
    if (values.empty())
    {
        return 0.0;
    }
    auto const middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::ranges::nth_element(values, middle);
    if (values.size() % 2 != 0)
    {
        return *middle;
    }
    return (*middle + *std::ranges::max_element(values.begin(), middle)) * 0.5;
}

[[nodiscard]] auto robustSpread(
    const std::vector<double>& values, double center
) -> double
{
    std::vector<double> deviations;
    deviations.reserve(values.size());
    for (double const value : values)
    {
        deviations.push_back(std::abs(value - center));
    }
    return MEDIAN_DEVIATION_TO_STANDARD_DEVIATION * median(std::move(deviations));
}

[[nodiscard]] auto isFinite(
    const EyeTrackingFeatures& features
) -> bool
{
    return std::isfinite(features.eyeX) && std::isfinite(features.eyeY) &&
           std::isfinite(features.headX) && std::isfinite(features.headY) &&
           std::isfinite(features.rayX) && std::isfinite(features.rayY) &&
           std::isfinite(features.scale) && features.scale > 0.0;
}

[[nodiscard]] auto targetHasValidCoordinates(
    const EyeTrackingCalibrationTarget& target
) -> bool
{
    return std::isfinite(target.target.x) && std::isfinite(target.target.y) &&
           target.target.x >= 0.0F && target.target.x <= 1.0F && target.target.y >= 0.0F &&
           target.target.y <= 1.0F;
}

[[nodiscard]] auto finiteSamples(
    const EyeTrackingCalibrationTarget& target
) -> std::vector<EyeTrackingFeatures>
{
    std::vector<EyeTrackingFeatures> samples;
    samples.reserve(target.samples.size());
    std::ranges::copy_if(target.samples, std::back_inserter(samples), isFinite);
    return samples;
}

[[nodiscard]] auto referenceScaleOf(
    const std::vector<EyeTrackingCalibrationTarget>& targets
) -> double
{
    std::vector<double> scales;
    for (auto const& target : targets)
    {
        for (auto const& sample : finiteSamples(target))
        {
            scales.push_back(sample.scale);
        }
    }
    return median(std::move(scales));
}

[[nodiscard]] auto estimateEyeGain(
    const std::vector<EyeTrackingCalibrationTarget>& targets, int axis
) -> double
{
    auto const eye = [axis](const EyeTrackingFeatures& sample) -> double {
        return axis == 0 ? sample.eyeX : sample.eyeY;
    };
    auto const head = [axis](const EyeTrackingFeatures& sample) -> double {
        return axis == 0 ? sample.headX : sample.headY;
    };

    double covariance = 0.0;
    double variance = 0.0;
    for (auto const& target : targets)
    {
        auto const samples = finiteSamples(target);
        if (samples.size() < MINIMUM_RETAINED_SAMPLES_PER_TARGET)
        {
            continue;
        }
        std::vector<double> eyes;
        std::vector<double> heads;
        for (auto const& sample : samples)
        {
            eyes.push_back(eye(sample));
            heads.push_back(head(sample));
        }
        double const eyeCenter = median(eyes);
        double const headCenter = median(heads);
        double const eyeLimit = MAXIMUM_GAIN_SAMPLE_DEVIATION *
                                std::max(robustSpread(eyes, eyeCenter), MINIMUM_ANGLE_DEVIATION);
        double const headLimit = MAXIMUM_GAIN_SAMPLE_DEVIATION *
                                 std::max(robustSpread(heads, headCenter), MINIMUM_ANGLE_DEVIATION);
        for (std::size_t index = 0; index < samples.size(); ++index)
        {
            double const eyeDeviation = eyes.at(index) - eyeCenter;
            double const headDeviation = heads.at(index) - headCenter;
            if (std::abs(eyeDeviation) <= eyeLimit && std::abs(headDeviation) <= headLimit)
            {
                covariance -= eyeDeviation * headDeviation;
                variance += headDeviation * headDeviation;
            }
        }
    }

    double const slope = (covariance + GAIN_PRIOR_WEIGHT) / (variance + GAIN_PRIOR_WEIGHT);
    if (!std::isfinite(slope) || slope <= 0.0)
    {
        return 1.0;
    }
    return std::clamp(1.0 / slope, MINIMUM_EYE_GAIN, MAXIMUM_EYE_GAIN);
}

[[nodiscard]] auto solveRidge(
    const std::vector<std::array<double, EyeTrackingCalibrationModel::TERM_COUNT>>& rows,
    const std::vector<double>& values
) -> std::optional<std::array<double, EyeTrackingCalibrationModel::TERM_COUNT>>
{
    constexpr int columns = static_cast<int>(EyeTrackingCalibrationModel::TERM_COUNT);
    auto const rowCount = static_cast<int>(rows.size());
    cv::Mat design(rowCount + columns, columns, CV_64F, cv::Scalar(0.0));
    cv::Mat targets(rowCount + columns, 1, CV_64F, cv::Scalar(0.0));
    for (int row = 0; row < rowCount; ++row)
    {
        for (int column = 0; column < columns; ++column)
        {
            design.at<double>(row, column) =
                rows.at(static_cast<std::size_t>(row)).at(static_cast<std::size_t>(column));
        }
        targets.at<double>(row, 0) = values.at(static_cast<std::size_t>(row));
    }
    for (int column = 0; column < columns; ++column)
    {
        design.at<double>(rowCount + column, column) =
            std::sqrt(TERM_PENALTIES.at(static_cast<std::size_t>(column)));
    }

    cv::Mat solution;
    if (!cv::solve(design, targets, solution, cv::DECOMP_SVD) || solution.rows != columns)
    {
        return std::nullopt;
    }
    std::array<double, EyeTrackingCalibrationModel::TERM_COUNT> coefficients{};
    for (int column = 0; column < columns; ++column)
    {
        double const value = solution.at<double>(column, 0);
        if (!std::isfinite(value))
        {
            return std::nullopt;
        }
        coefficients.at(static_cast<std::size_t>(column)) = value;
    }
    return coefficients;
}

} // namespace

auto eyeTrackingCalibrationFailureReasonToString(
    EyeTrackingCalibrationFailureReason reason
) -> const char*
{
    switch (reason)
    {
    case EyeTrackingCalibrationFailureReason::None:
        return "No failure";
    case EyeTrackingCalibrationFailureReason::NotCalibrating:
        return "Eye-tracking calibration was not active";
    case EyeTrackingCalibrationFailureReason::TooFewValidTargets:
        return "Too few valid calibration targets";
    case EyeTrackingCalibrationFailureReason::InsufficientSamples:
        return "Insufficient usable samples for one or more targets";
    case EyeTrackingCalibrationFailureReason::InsufficientHorizontalCoverage:
        return "Calibration targets do not cover enough horizontal space";
    case EyeTrackingCalibrationFailureReason::InsufficientVerticalCoverage:
        return "Calibration targets do not cover enough vertical space";
    case EyeTrackingCalibrationFailureReason::InsufficientSpatialGridCoverage:
        return "Calibration targets do not cover all required spatial regions";
    case EyeTrackingCalibrationFailureReason::RegressionFailed:
        return "Regression model fitting failed";
    case EyeTrackingCalibrationFailureReason::CrossValidationMeanErrorExceeded:
        return "Mean cross-validation error exceeded the threshold";
    case EyeTrackingCalibrationFailureReason::CrossValidationMaxErrorExceeded:
        return "Maximum cross-validation error exceeded the threshold";
    case EyeTrackingCalibrationFailureReason::InvalidCrossValidationResult:
        return "Cross-validation produced an invalid result";
    }

    return "Unknown eye-tracking calibration failure";
}

auto EyeTrackingCalibrationModel::fit(
    const std::vector<EyeTrackingCalibrationTarget>& targets,
    EyeTrackingCalibrationDiagnostics* diagnostics
) -> std::optional<EyeTrackingCalibrationModel>
{
    EyeTrackingCalibrationDiagnostics localDiagnostics{};
    auto& report = diagnostics != nullptr ? *diagnostics : localDiagnostics;

    report = {};
    report.inputTargetCount = targets.size();
    report.minimumRetainedSamples = std::numeric_limits<std::size_t>::max();

    EyeTrackingCalibrationModel model;
    model.referenceScale_ = referenceScaleOf(targets);
    model.eyeGain_ = {estimateEyeGain(targets, 0), estimateEyeGain(targets, 1)};

    std::vector<TargetMean> means;
    means.reserve(targets.size());

    for (auto const& target : targets)
    {
        if (!targetHasValidCoordinates(target))
        {
            ++report.invalidTargetCount;
            continue;
        }

        bool const enoughRawSamples = target.samples.size() >= GAZE_MINIMUM_SAMPLES_PER_TARGET;
        if (enoughRawSamples)
        {
            ++report.targetsWithEnoughRawSamples;
        }
        else
        {
            ++report.targetsWithInsufficientRawSamples;
        }

        std::vector<double> horizontal;
        std::vector<double> vertical;
        for (auto const& sample : finiteSamples(target))
        {
            if (auto const plane = model.planePoint(sample))
            {
                horizontal.push_back(plane->x);
                vertical.push_back(plane->y);
            }
        }
        double const centerX = median(horizontal);
        double const centerY = median(vertical);
        double const limitX = MAXIMUM_SAMPLE_DEVIATION *
                              std::max(robustSpread(horizontal, centerX), MINIMUM_ANGLE_DEVIATION);
        double const limitY = MAXIMUM_SAMPLE_DEVIATION *
                              std::max(robustSpread(vertical, centerY), MINIMUM_ANGLE_DEVIATION);
        cv::Point2d sum;
        std::size_t retained = 0;
        for (std::size_t index = 0; index < horizontal.size(); ++index)
        {
            if (std::abs(horizontal.at(index) - centerX) <= limitX &&
                std::abs(vertical.at(index) - centerY) <= limitY)
            {
                sum += cv::Point2d(horizontal.at(index), vertical.at(index));
                ++retained;
            }
        }

        if (retained < MINIMUM_RETAINED_SAMPLES_PER_TARGET)
        {
            ++report.targetsWithInsufficientRetainedSamples;
            continue;
        }

        ++report.targetsWithEnoughRetainedSamples;
        report.minimumRetainedSamples = std::min(report.minimumRetainedSamples, retained);
        report.maximumRetainedSamples = std::max(report.maximumRetainedSamples, retained);

        if (enoughRawSamples)
        {
            means.push_back(
                {.target = cv::Point2d(target.target.x, target.target.y),
                 .plane = sum * (1.0 / static_cast<double>(retained))}
            );
        }
    }

    if (report.targetsWithEnoughRetainedSamples == 0)
    {
        report.minimumRetainedSamples = 0;
    }

    report.validTargetCount = means.size();

    if (means.size() < GAZE_MINIMUM_CALIBRATION_TARGETS)
    {
        report.failureReason = report.targetsWithInsufficientRawSamples > 0 ||
                                       report.targetsWithInsufficientRetainedSamples > 0
                                   ? EyeTrackingCalibrationFailureReason::InsufficientSamples
                                   : EyeTrackingCalibrationFailureReason::TooFewValidTargets;
        return std::nullopt;
    }

    auto const [minimumX, maximumX] =
        std::ranges::minmax(means | std::views::transform([](const TargetMean& mean) -> double {
                                return mean.target.x;
                            }));
    auto const [minimumY, maximumY] =
        std::ranges::minmax(means | std::views::transform([](const TargetMean& mean) -> double {
                                return mean.target.y;
                            }));
    report.horizontalSpan = maximumX - minimumX;
    report.verticalSpan = maximumY - minimumY;

    if (report.horizontalSpan < MINIMUM_TARGET_SPAN)
    {
        report.failureReason = EyeTrackingCalibrationFailureReason::InsufficientHorizontalCoverage;
        return std::nullopt;
    }
    if (report.verticalSpan < MINIMUM_TARGET_SPAN)
    {
        report.failureReason = EyeTrackingCalibrationFailureReason::InsufficientVerticalCoverage;
        return std::nullopt;
    }

    std::array<std::size_t, SPATIAL_GRID_BAND_COUNT> horizontalBands{};
    std::array<std::size_t, SPATIAL_GRID_BAND_COUNT> verticalBands{};
    for (auto const& mean : means)
    {
        auto const band = [](double coordinate) -> std::size_t {
            return std::min(
                static_cast<std::size_t>(coordinate * SPATIAL_GRID_BAND_COUNT),
                SPATIAL_GRID_BAND_COUNT - 1
            );
        };
        ++horizontalBands.at(band(mean.target.x));
        ++verticalBands.at(band(mean.target.y));
    }
    if (std::ranges::any_of(horizontalBands, [](std::size_t count) -> bool { return count < 2; }) ||
        std::ranges::any_of(verticalBands, [](std::size_t count) -> bool { return count < 2; }))
    {
        report.failureReason = EyeTrackingCalibrationFailureReason::InsufficientSpatialGridCoverage;
        return std::nullopt;
    }

    for (int axis = 0; axis < 2; ++axis)
    {
        auto const coordinate = [axis](const TargetMean& mean) -> double {
            return axis == 0 ? mean.plane.x : mean.plane.y;
        };
        double mean = 0.0;
        for (auto const& target : means)
        {
            mean += coordinate(target);
        }
        mean /= static_cast<double>(means.size());
        double variance = 0.0;
        for (auto const& target : means)
        {
            variance += (coordinate(target) - mean) * (coordinate(target) - mean);
        }
        double const spread = std::sqrt(variance / static_cast<double>(means.size()));
        if (!std::isfinite(spread) || spread < MINIMUM_PLANE_SPREAD)
        {
            ++report.regressionFailures;
            report.failureReason = EyeTrackingCalibrationFailureReason::RegressionFailed;
            return std::nullopt;
        }
        model.planeMean_.at(static_cast<std::size_t>(axis)) = mean;
        model.planeSpread_.at(static_cast<std::size_t>(axis)) = spread;
    }

    std::vector<double> targetErrors;
    targetErrors.reserve(means.size());
    for (std::size_t heldOut = 0; heldOut < means.size(); ++heldOut)
    {
        std::vector<TargetMean> training;
        training.reserve(means.size() - 1);
        for (std::size_t index = 0; index < means.size(); ++index)
        {
            if (index != heldOut)
            {
                training.push_back(means.at(index));
            }
        }

        auto trainingModel = model;
        if (!trainingModel.fitMapping(training))
        {
            ++report.regressionFailures;
            report.failureReason = EyeTrackingCalibrationFailureReason::RegressionFailed;
            return std::nullopt;
        }

        auto const prediction = trainingModel.mapPlane(means.at(heldOut).plane);
        if (!prediction)
        {
            report.failureReason = EyeTrackingCalibrationFailureReason::RegressionFailed;
            return std::nullopt;
        }

        double const error = std::hypot(
            static_cast<double>(prediction->x) - means.at(heldOut).target.x,
            static_cast<double>(prediction->y) - means.at(heldOut).target.y
        );
        if (!std::isfinite(error))
        {
            report.failureReason =
                EyeTrackingCalibrationFailureReason::InvalidCrossValidationResult;
            return std::nullopt;
        }

        targetErrors.push_back(error);
        report.crossValidationTargetsEvaluated = targetErrors.size();
    }

    report.meanCrossValidationError =
        std::accumulate(targetErrors.begin(), targetErrors.end(), 0.0) /
        static_cast<double>(targetErrors.size());
    report.maximumCrossValidationError = *std::ranges::max_element(targetErrors);

    report.meanErrorExceeded = report.meanCrossValidationError > MAXIMUM_MEAN_CALIBRATION_ERROR;
    report.maximumErrorExceeded =
        report.maximumCrossValidationError > MAXIMUM_TARGET_CALIBRATION_ERROR;

    if (report.meanErrorExceeded || report.maximumErrorExceeded)
    {
        report.failureReason =
            report.meanErrorExceeded
                ? EyeTrackingCalibrationFailureReason::CrossValidationMeanErrorExceeded
                : EyeTrackingCalibrationFailureReason::CrossValidationMaxErrorExceeded;
        return std::nullopt;
    }

    if (!model.fitMapping(means))
    {
        ++report.regressionFailures;
        report.failureReason = EyeTrackingCalibrationFailureReason::RegressionFailed;
        return std::nullopt;
    }

    model.crossValidationError_ = report.meanCrossValidationError;
    model.valid_ = true;
    report.failureReason = EyeTrackingCalibrationFailureReason::None;
    return model;
}

auto EyeTrackingCalibrationModel::gazeAngle(
    const EyeTrackingFeatures& features
) const -> cv::Point2d
{
    return {
        (eyeGain_.at(0) * features.eyeX) + features.headX,
        (eyeGain_.at(1) * features.eyeY) + features.headY};
}

auto EyeTrackingCalibrationModel::planePoint(
    const EyeTrackingFeatures& features
) const -> std::optional<cv::Point2d>
{
    if (!isFinite(features) || !std::isfinite(referenceScale_) || referenceScale_ <= 0.0)
    {
        return std::nullopt;
    }
    auto const angle = gazeAngle(features);
    cv::Vec3d const gaze = directionOf(angle.x, angle.y);
    cv::Vec3d const ray = cv::normalize(cv::Vec3d(features.rayX, features.rayY, 1.0));
    cv::Vec3d const axis = cv::Vec3d(0.0, 0.0, 1.0).cross(ray);
    double const sine = cv::norm(axis);
    cv::Vec3d direction = gaze;
    if (sine > MINIMUM_RAY_ROTATION)
    {
        cv::Vec3d const unit = axis * (1.0 / sine);
        double const cosine = ray(2);
        direction = (gaze * cosine) + (unit.cross(gaze) * sine) +
                    (unit * (unit.dot(gaze) * (1.0 - cosine)));
    }
    if (!(direction(2) < -MINIMUM_PLANE_DEPTH))
    {
        return std::nullopt;
    }
    double const distance = referenceScale_ / features.scale;
    cv::Point2d const plane(
        distance * (features.rayX - (direction(0) / direction(2))),
        distance * (features.rayY - (direction(1) / direction(2)))
    );
    if (!std::isfinite(plane.x) || !std::isfinite(plane.y))
    {
        return std::nullopt;
    }
    return plane;
}

auto EyeTrackingCalibrationModel::terms(
    cv::Point2d plane
) const -> Terms
{
    double const x = (plane.x - planeMean_.at(0)) / planeSpread_.at(0);
    double const y = (plane.y - planeMean_.at(1)) / planeSpread_.at(1);
    return {1.0, x, y, x * x, x * y, y * y};
}

auto EyeTrackingCalibrationModel::mapPlane(
    cv::Point2d plane
) const -> std::optional<cv::Point2f>
{
    auto const values = terms(plane);
    std::array<double, 2> screen{};
    for (std::size_t axis = 0; axis < screen.size(); ++axis)
    {
        screen.at(axis) =
            std::inner_product(values.begin(), values.end(), coefficients_.at(axis).begin(), 0.0);
    }
    auto const x = static_cast<float>(screen.at(0));
    auto const y = static_cast<float>(screen.at(1));
    if (!std::isfinite(x) || !std::isfinite(y))
    {
        return std::nullopt;
    }
    return cv::Point2f(x, y);
}

auto EyeTrackingCalibrationModel::fitMapping(
    const std::vector<TargetMean>& means
) -> bool
{
    std::vector<Terms> rows;
    rows.reserve(means.size());
    for (auto const& mean : means)
    {
        rows.push_back(terms(mean.plane));
    }
    for (std::size_t axis = 0; axis < coefficients_.size(); ++axis)
    {
        std::vector<double> values;
        values.reserve(means.size());
        for (auto const& mean : means)
        {
            values.push_back(axis == 0 ? mean.target.x : mean.target.y);
        }
        auto const coefficients = solveRidge(rows, values);
        if (!coefficients)
        {
            return false;
        }
        coefficients_.at(axis) = *coefficients;
    }
    return true;
}

auto EyeTrackingCalibrationModel::predict(
    const EyeTrackingFeatures& features
) const -> std::optional<cv::Point2f>
{
    if (!valid_)
    {
        return std::nullopt;
    }
    auto const plane = planePoint(features);
    if (!plane)
    {
        return std::nullopt;
    }
    return mapPlane(*plane);
}

auto EyeTrackingCalibrationModel::isValid() const -> bool
{
    return valid_;
}

auto EyeTrackingCalibrationModel::confidence() const -> float
{
    if (!valid_ || !std::isfinite(crossValidationError_) || crossValidationError_ < 0.0)
    {
        return 0.0F;
    }

    return static_cast<float>(std::exp(-2.5 * crossValidationError_));
}

auto EyeTrackingCalibrationModel::eyeGain() const -> const std::array<double, 2>&
{
    return eyeGain_;
}

auto EyeTrackingCalibrationModel::anatomy() const -> const EyeAnatomy&
{
    return anatomy_;
}

void EyeTrackingCalibrationModel::setAnatomy(
    const EyeAnatomy& anatomy
)
{
    anatomy_ = anatomy;
}

auto EyeTrackingCalibrationModel::isUsable() const -> bool
{
    auto const finite = [](double value) -> bool {
        return std::isfinite(value) && std::abs(value) <= MAXIMUM_PROFILE_VALUE;
    };
    auto const positive = [&finite](double value) -> bool { return finite(value) && value > 0.0; };
    return std::isfinite(crossValidationError_) && crossValidationError_ >= 0.0 &&
           crossValidationError_ <= MAXIMUM_MEAN_CALIBRATION_ERROR && positive(referenceScale_) &&
           std::ranges::all_of(eyeGain_, positive) && std::ranges::all_of(planeMean_, finite) &&
           std::ranges::all_of(planeSpread_, positive) &&
           std::ranges::all_of(anatomy_.restingYaw, finite) && finite(anatomy_.restingPitch) &&
           std::ranges::all_of(
               anatomy_.eyeballs,
               [&finite, &positive](const Eyeball& eyeball) -> bool {
                   return positive(eyeball.radius) && finite(eyeball.center(0)) &&
                          finite(eyeball.center(1)) && finite(eyeball.center(2));
               }
           ) &&
           std::ranges::all_of(coefficients_, [&finite](const Terms& axis) -> bool {
               return std::ranges::all_of(axis, finite);
           });
}

auto EyeTrackingCalibrationModel::save(
    const std::string& path
) const -> bool
{
    if (!valid_ || path.empty() || !isUsable())
    {
        return false;
    }

    return writeProfileFile(pathFromUtf8(path), [this](std::ostream& output) -> void {
        output.precision(17);
        output << PROFILE_SIGNATURE << ' ' << PROFILE_VERSION << ' ' << crossValidationError_
               << '\n';
        output << referenceScale_ << ' ' << eyeGain_.at(0) << ' ' << eyeGain_.at(1) << '\n';
        output << planeMean_.at(0) << ' ' << planeMean_.at(1) << ' ' << planeSpread_.at(0) << ' '
               << planeSpread_.at(1) << '\n';
        for (auto const& axis : coefficients_)
        {
            for (double const value : axis)
            {
                output << value << ' ';
            }
            output << '\n';
        }

        for (auto const& eyeball : anatomy_.eyeballs)
        {
            output << eyeball.center(0) << ' ' << eyeball.center(1) << ' ' << eyeball.center(2)
                   << ' ' << eyeball.radius << '\n';
        }
        output << anatomy_.restingYaw.at(0) << ' ' << anatomy_.restingYaw.at(1) << ' '
               << anatomy_.restingPitch << '\n';
    });
}

auto EyeTrackingCalibrationModel::load(
    const std::string& path
) -> bool
{
    if (path.empty())
    {
        return false;
    }

    auto readModel = [](std::istream& input, EyeTrackingCalibrationModel& model) -> bool {
        std::string signature;
        std::uint32_t version = 0;
        if (!(input >> signature >> version >> model.crossValidationError_) ||
            signature != PROFILE_SIGNATURE || version != PROFILE_VERSION)
        {
            return false;
        }
        if (!(input >> model.referenceScale_ >> model.eyeGain_.at(0) >> model.eyeGain_.at(1) >>
              model.planeMean_.at(0) >> model.planeMean_.at(1) >> model.planeSpread_.at(0) >>
              model.planeSpread_.at(1)))
        {
            return false;
        }
        for (auto& axis : model.coefficients_)
        {
            for (auto& value : axis)
            {
                if (!(input >> value))
                {
                    return false;
                }
            }
        }
        for (auto& eyeball : model.anatomy_.eyeballs)
        {
            if (!(input >> eyeball.center(0) >> eyeball.center(1) >> eyeball.center(2) >>
                  eyeball.radius))
            {
                return false;
            }
        }
        if (!(input >> model.anatomy_.restingYaw.at(0) >> model.anatomy_.restingYaw.at(1) >>
              model.anatomy_.restingPitch) ||
            !model.isUsable())
        {
            return false;
        }

        std::string extraData;
        if (input >> extraData)
        {
            return false;
        }

        model.valid_ = true;
        return true;
    };

    return readProfileFile(pathFromUtf8(path), [this, &readModel](std::istream& input) -> bool {
        EyeTrackingCalibrationModel loadedModel;
        if (!readModel(input, loadedModel))
        {
            return false;
        }
        *this = loadedModel;
        return true;
    });
}
