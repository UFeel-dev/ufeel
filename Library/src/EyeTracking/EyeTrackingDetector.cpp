#include "EyeTracking/EyeTrackingDetector.hpp"

#include "EyeTracking/EyeGazeDirection.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingGeometry.hpp"
#include "EyeTracking/IrisDetection/IrisLandmark.hpp"
#include "Utils/FrameChecker.hpp"
#include "Utils/FrameFormat.hpp"
#include "Utils/Log.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr auto CALIBRATION_SETTLE_TIME = std::chrono::milliseconds(1000);
constexpr auto DRIFT_ESTIMATE_WINDOW = std::chrono::milliseconds(500);
constexpr std::size_t MINIMUM_DRIFT_ESTIMATES = 3;
constexpr double MAXIMUM_EYE_ASPECT_RATIO = 0.65;
constexpr double HORIZONTAL_GAZE_SIGN = -1.0;
constexpr std::size_t IRIS_LANDMARK_COUNT = 5;
constexpr std::size_t EYE_CONTOUR_LANDMARK_COUNT = 71;
constexpr std::size_t CONTOUR_CORNER_1 = 0;
constexpr std::size_t CONTOUR_CORNER_2 = 8;
constexpr std::array<std::pair<std::size_t, std::size_t>, 3> CONTOUR_LID_PAIRS{
    {{11, 3}, {12, 4}, {13, 5}}};
constexpr std::size_t UPPER_LID_CENTER_FIRST = 10;
constexpr std::size_t UPPER_LID_CENTER_LAST = 14;
constexpr float GAZE_MINIMUM_OPENNESS = 0.8F;
constexpr float MINIMUM_PREDICTION = -0.25F;
constexpr float MAXIMUM_PREDICTION = 1.25F;
constexpr double MINIMUM_EYE_VISIBILITY = 0.2;
constexpr double COMFORTABLE_EYE_ANGLE = 0.5;
constexpr double EXTREME_EYE_ANGLE_RANGE = 0.4;
constexpr double FOCAL_LENGTH_RATIO = 0.8;

struct EyeCorners
{
    int outer;
    int inner;
};

constexpr EyeCorners LEFT_EYE{.outer = 263, .inner = 362};
constexpr EyeCorners RIGHT_EYE{.outer = 33, .inner = 133};

class IrisLandmarkProvider final : public ufeel::internal::EyeTrackingLandmarkProvider
{
public:

    explicit IrisLandmarkProvider(
        const std::string& modelDirectory
    )
        : landmarker_(modelDirectory)
    {
    }

    void loadImageToInput(
        const cv::Mat& frame
    ) override
    {
        landmarker_.loadImageToInput(frame);
    }

    void runInference() override
    {
        landmarker_.runInference();
    }

    void resetTracking() override
    {
        landmarker_.resetTracking();
    }

    void follow(
        const std::optional<cv::Rect2f>& face
    ) override
    {
        landmarker_.follow(face);
    }

    [[nodiscard]] auto getFaceRoi() const -> cv::Rect override
    {
        return landmarker_.getFaceRoi();
    }

    [[nodiscard]] auto getAllEyeLandmarks(
        bool leftEye, bool iris
    ) const -> std::vector<cv::Point2f> override
    {
        return landmarker_.getAllEyeLandmarks(leftEye, iris);
    }

    [[nodiscard]] auto getEyeRoi(
        bool leftEye
    ) const -> cv::Rect override
    {
        return landmarker_.getEyeRoi(leftEye);
    }

    [[nodiscard]] auto getFaceLandmarkAt(
        int index
    ) const -> cv::Point2f override
    {
        auto const landmark = landmarker_.getFaceLandmark3DAt(index);
        return {landmark.x, landmark.y};
    }

    [[nodiscard]] auto getFaceLandmark3DAt(
        int index
    ) const -> cv::Point3f override
    {
        return landmarker_.getFaceLandmark3DAt(index);
    }

private:

    my::IrisLandmark landmarker_;
};

[[nodiscard]] auto contourOffset(
    cv::Point2f corner1,
    cv::Point2f corner2,
    const std::vector<cv::Point2f>& contour,
    cv::Point2f point
) -> std::optional<cv::Point2d>
{
    cv::Point2d const axis(
        static_cast<double>(corner2.x - corner1.x), static_cast<double>(corner2.y - corner1.y)
    );
    double const axisLength = cv::norm(axis);
    auto const contourCorner1 = contour.at(CONTOUR_CORNER_1);
    auto const contourCorner2 = contour.at(CONTOUR_CORNER_2);
    double const width = cv::norm(contourCorner2 - contourCorner1);
    if (!std::isfinite(axisLength) || !std::isfinite(width) || axisLength < 2.0 || width < 2.0)
    {
        return std::nullopt;
    }
    cv::Point2d const along = axis * (1.0 / axisLength);
    cv::Point2d const across(-along.y, along.x);
    cv::Point2d const offset(
        static_cast<double>(point.x) - ((contourCorner1.x + contourCorner2.x) * 0.5),
        static_cast<double>(point.y) - ((contourCorner1.y + contourCorner2.y) * 0.5)
    );
    cv::Point2d const result(offset.dot(along) / width, offset.dot(across) / width);
    if (!std::isfinite(result.x) || !std::isfinite(result.y))
    {
        return std::nullopt;
    }
    return result;
}

[[nodiscard]] auto upperLidCenter(
    const std::vector<cv::Point2f>& contour
) -> cv::Point2f
{
    cv::Point2f sum;
    for (std::size_t index = UPPER_LID_CENTER_FIRST; index <= UPPER_LID_CENTER_LAST; ++index)
    {
        sum += contour.at(index);
    }
    return sum * (1.0F / static_cast<float>(UPPER_LID_CENTER_LAST - UPPER_LID_CENTER_FIRST + 1));
}

[[nodiscard]] auto contourAspectRatio(
    const std::vector<cv::Point2f>& contour
) -> double
{
    double opening = 0.0;
    for (auto const& [upper, lower] : CONTOUR_LID_PAIRS)
    {
        opening += cv::norm(contour.at(upper) - contour.at(lower));
    }
    return opening / (static_cast<double>(CONTOUR_LID_PAIRS.size()) *
                      cv::norm(contour.at(CONTOUR_CORNER_2) - contour.at(CONTOUR_CORNER_1)));
}

[[nodiscard]] auto directionFlags(
    int horizontal, int vertical
) -> std::uint32_t
{
    std::uint32_t flags = 0;
    if (horizontal < 0)
    {
        flags |= EyeTrackingLeft;
    }
    else if (horizontal > 0)
    {
        flags |= EyeTrackingRight;
    }
    if (vertical < 0)
    {
        flags |= EyeTrackingUp;
    }
    else if (vertical > 0)
    {
        flags |= EyeTrackingDown;
    }
    return flags == 0 ? EyeTrackingCenter : flags;
}

[[nodiscard]] auto eyeAspectRatio(
    cv::Point2f corner1,
    cv::Point2f corner2,
    cv::Point2f upper1,
    cv::Point2f lower1,
    cv::Point2f upper2,
    cv::Point2f lower2
) -> double
{
    double const width = cv::norm(corner2 - corner1);
    double const firstHeight = cv::norm(upper1 - lower1);
    double const secondHeight = cv::norm(upper2 - lower2);
    return (firstHeight + secondHeight) / (2.0 * width);
}

[[nodiscard]] auto qualityOf(
    double eyeAngle,
    double leftEar,
    double rightEar,
    double imageEyeSpan,
    double minimumFrameDimension
) -> float
{
    double const scaleQuality =
        std::clamp(imageEyeSpan / (minimumFrameDimension * 0.10), 0.35, 1.0);
    double const angleQuality = std::clamp(
        1.0 - (std::max(eyeAngle - COMFORTABLE_EYE_ANGLE, 0.0) / EXTREME_EYE_ANGLE_RANGE), 0.35, 1.0
    );
    double const opennessQuality = std::clamp(std::min(leftEar, rightEar) / 0.25, 0.45, 1.0);
    return static_cast<float>(
        (0.45 * scaleQuality) + (0.35 * angleQuality) + (0.20 * opennessQuality)
    );
}

} // namespace

EyeTrackingDetector::EyeTrackingDetector(
    const std::string& modelDirectory
)
    : EyeTrackingDetector(std::make_unique<IrisLandmarkProvider>(modelDirectory + "/EyeTracking"))
{
}

EyeTrackingDetector::EyeTrackingDetector(
    std::unique_ptr<ufeel::internal::EyeTrackingLandmarkProvider> landmarkProvider
)
    : landmarkProvider_(std::move(landmarkProvider))
{
    if (!landmarkProvider_)
    {
        throw std::invalid_argument("eye tracking landmark provider must not be null");
    }
}

EyeTrackingDetector::~EyeTrackingDetector() = default;

void EyeTrackingDetector::toggleEyeTrackingDetection(
    bool state
)
{
    processEnable_ = state;
    if (!state)
    {
        resetTracking();
        landmarkProvider_->resetTracking();
    }
    logMessage(LogLevel::Debug, state ? "Eye tracking enabled" : "Eye tracking disabled");
}

void EyeTrackingDetector::setHeadWeight(
    float weight
)
{
    if (std::isfinite(weight))
    {
        gazeDirection_.setHeadWeight(weight);
    }
}

auto EyeTrackingDetector::process(
    const cv::Mat& frame, Clock::time_point now
) -> EyeTrackingResult
{
    if (frameChecker_.isFrameIdentical(frame))
    {
        return frameChecker_.getResult();
    }

    result_ = processFrame(frame, now);
    if (result_.status == EyeTrackingStatus::Valid)
    {
        frameChecker_.setFrame(frame);
        frameChecker_.setResult(result_);
    }
    return result_;
}

auto EyeTrackingDetector::preview(
    const cv::Mat& frame, Clock::time_point now
) -> EyeTrackingResult
{
    auto saved = trackingState();
    landmarkProvider_->resetTracking();
    try
    {
        auto result = processFrame(frame, now);
        restoreTrackingState(std::move(saved));
        landmarkProvider_->resetTracking();
        return result;
    }
    catch (...)
    {
        restoreTrackingState(std::move(saved));
        landmarkProvider_->resetTracking();
        throw;
    }
}

auto EyeTrackingDetector::trackingState() const -> TrackingState
{
    return {
        .calibrationTargets = calibrationTargets_,
        .calibrationGazeSamples = calibrationGazeSamples_,
        .gazeFilter = gazeFilter_,
        .recentEstimates = recentEstimates_,
        .blinkTracker = blinkTracker_,
        .gazeDirection = gazeDirection_,
        .heldResult = heldResult_,
        .result = result_,
    };
}

void EyeTrackingDetector::restoreTrackingState(
    TrackingState state
)
{
    calibrationTargets_ = std::move(state.calibrationTargets);
    calibrationGazeSamples_ = std::move(state.calibrationGazeSamples);
    gazeFilter_ = state.gazeFilter;
    recentEstimates_ = std::move(state.recentEstimates);
    blinkTracker_ = state.blinkTracker;
    gazeDirection_ = std::move(state.gazeDirection);
    heldResult_ = state.heldResult;
    result_ = state.result;
}

auto EyeTrackingDetector::processFrame(
    const cv::Mat& frame, Clock::time_point now
) -> EyeTrackingResult
{
    EyeTrackingResult result;
    if (!processEnable_)
    {
        result.status = EyeTrackingStatus::Disabled;
        return result;
    }
    if (frame.empty())
    {
        result.status = EyeTrackingStatus::FrameUnavailable;
        return result;
    }

    EyeObservation observation;
    EyeTrackingStatus featureStatus = EyeTrackingStatus::FaceUnavailable;
    float featureQuality = 0.0F;
    auto const features = extractFeatures(frame, observation, featureStatus, featureQuality);

    if (!observation.aspectRatios)
    {
        resetTracking();
        result.status = featureStatus;
        result.blinkCount = blinkTracker_.state().blinkCount;
        return result;
    }

    auto const blink = blinkTracker_.update(
        observation.aspectRatios->first, observation.aspectRatios->second, now
    );
    auto const applyEyes = [&blink](EyeTrackingResult& target) -> void {
        target.leftOpenness = blink.leftOpenness;
        target.rightOpenness = blink.rightOpenness;
        target.eyeState = EyeStateTracked | (blink.leftClosed ? EyeStateLeftClosed : 0U) |
                          (blink.rightClosed ? EyeStateRightClosed : 0U);
        target.blinkCount = blink.blinkCount;
        target.eyesClosedSeconds = blink.eyesClosedSeconds;
    };

    if (blink.leftClosed || blink.rightClosed ||
        std::min(blink.leftOpenness, blink.rightOpenness) < GAZE_MINIMUM_OPENNESS)
    {
        result = heldResult_.value_or(EyeTrackingResult{.status = statusWithoutPosition()});
        applyEyes(result);
        return result;
    }

    if (observation.gaze)
    {
        auto const gaze = gazeDirection_.update(*observation.gaze, now);
        result.gazeX = gaze.x;
        result.gazeY = gaze.y;
        result.directions = directionFlags(gaze.horizontal, gaze.vertical);
    }
    else
    {
        gazeDirection_.resetMotion();
    }
    applyEyes(result);

    auto const hold = [this, &result]() -> EyeTrackingResult {
        heldResult_ = result;
        return result;
    };

    if (!features)
    {
        gazeFilter_.reset();
        result.status = featureStatus;
        return hold();
    }

    if (calibrationActive_)
    {
        if (calibrationTargetIndex_ && *calibrationTargetIndex_ < calibrationTargets_.size())
        {
            auto& samples = calibrationTargets_.at(*calibrationTargetIndex_).samples;
            if (calibrationTargetSetAt_ &&
                now - *calibrationTargetSetAt_ >= CALIBRATION_SETTLE_TIME &&
                samples.size() < GAZE_MAXIMUM_SAMPLES_PER_TARGET)
            {
                samples.push_back(*features);
                if (observation.gaze)
                {
                    calibrationGazeSamples_.at(*calibrationTargetIndex_)
                        .push_back(*observation.gaze);
                }
            }
        }
        result.status = EyeTrackingStatus::Calibrating;
        result.confidence = featureQuality;
        return hold();
    }
    if (!calibrationModel_.isValid())
    {
        result.status = EyeTrackingStatus::NotCalibrated;
        return hold();
    }

    auto const prediction = calibrationModel_.predict(*features);
    if (!prediction)
    {
        result.status = EyeTrackingStatus::LowQuality;
        return hold();
    }
    recordEstimate(*prediction, now);
    auto const corrected = driftCorrection_.apply(*prediction);
    if (corrected.x < MINIMUM_PREDICTION || corrected.x > MAXIMUM_PREDICTION ||
        corrected.y < MINIMUM_PREDICTION || corrected.y > MAXIMUM_PREDICTION)
    {
        result.status = EyeTrackingStatus::LowQuality;
        return hold();
    }

    cv::Point2f const rawEyeTracking(
        std::clamp(corrected.x, 0.0F, 1.0F), std::clamp(corrected.y, 0.0F, 1.0F)
    );
    cv::Point2f const estimatedEyeTracking =
        gazeFilter_.update(rawEyeTracking, featureQuality, now);

    result.recordedX = rawEyeTracking.x;
    result.recordedY = rawEyeTracking.y;
    result.x = estimatedEyeTracking.x;
    result.y = estimatedEyeTracking.y;
    result.confidence = featureQuality * calibrationModel_.confidence();
    result.status = EyeTrackingStatus::Valid;
    return hold();
}

auto EyeTrackingDetector::statusWithoutPosition() const -> EyeTrackingStatus
{
    if (calibrationActive_)
    {
        return EyeTrackingStatus::Calibrating;
    }
    return calibrationModel_.isValid() ? EyeTrackingStatus::LowQuality
                                       : EyeTrackingStatus::NotCalibrated;
}

void EyeTrackingDetector::recordEstimate(
    cv::Point2f estimate, Clock::time_point now
)
{
    recentEstimates_.push_back({.point = estimate, .time = now});
    while (!recentEstimates_.empty() && now - recentEstimates_.front().time > DRIFT_ESTIMATE_WINDOW)
    {
        recentEstimates_.pop_front();
    }
}

void EyeTrackingDetector::follow(
    const std::optional<cv::Rect2f>& face
)
{
    landmarkProvider_->follow(face);
}

void EyeTrackingDetector::resetTracking()
{
    gazeFilter_.reset();
    gazeDirection_.resetMotion();
    blinkTracker_.interrupt();
    heldResult_.reset();
    recentEstimates_.clear();
}

void EyeTrackingDetector::resetEstimates()
{
    gazeFilter_.reset();
    heldResult_.reset();
    recentEstimates_.clear();
}

void EyeTrackingDetector::beginCalibration()
{
    calibrationTargets_.clear();
    calibrationGazeSamples_.clear();
    calibrationTargetIndex_.reset();
    calibrationTargetSetAt_.reset();
    resetEstimates();
    calibrationActive_ = true;
    lastCalibrationDiagnostics_ = {};
}

auto EyeTrackingDetector::setCalibrationTarget(
    float x, float y, Clock::time_point now
) -> bool
{
    if (!calibrationActive_ || !std::isfinite(x) || !std::isfinite(y) || x < 0.0F || x > 1.0F ||
        y < 0.0F || y > 1.0F)
    {
        return false;
    }

    cv::Point2f const newTarget(x, y);
    auto const previousTargetIndex = calibrationTargetIndex_;
    auto target = std::ranges::find_if(
        calibrationTargets_, [&newTarget](EyeTrackingCalibrationTarget const& item) -> bool {
            return cv::norm(item.target - newTarget) < 1.0e-4;
        }
    );
    std::size_t targetIndex = 0;
    if (target == calibrationTargets_.end())
    {
        if (calibrationTargets_.size() >= GAZE_MAXIMUM_CALIBRATION_TARGETS)
        {
            return false;
        }
        calibrationTargets_.push_back({.target = newTarget, .samples = {}});
        calibrationGazeSamples_.emplace_back();
        targetIndex = calibrationTargets_.size() - 1;
    }
    else
    {
        targetIndex = static_cast<std::size_t>(std::distance(calibrationTargets_.begin(), target));
    }
    calibrationTargetIndex_ = targetIndex;
    if (!previousTargetIndex || *previousTargetIndex != targetIndex)
    {
        calibrationTargetSetAt_ = now;
    }
    return true;
}

auto EyeTrackingDetector::finishCalibration() -> bool
{
    if (!calibrationActive_)
    {
        lastCalibrationDiagnostics_ = {};
        lastCalibrationDiagnostics_.failureReason =
            EyeTrackingCalibrationFailureReason::NotCalibrating;
        return false;
    }

    calibrationActive_ = false;
    calibrationTargetIndex_.reset();
    calibrationTargetSetAt_.reset();

    auto fittedModel =
        EyeTrackingCalibrationModel::fit(calibrationTargets_, &lastCalibrationDiagnostics_);

    std::vector<std::pair<cv::Point2f, std::vector<EyeGazeSample>>> gazeTargets;
    gazeTargets.reserve(calibrationTargets_.size());
    for (std::size_t index = 0; index < calibrationTargets_.size(); ++index)
    {
        gazeTargets.emplace_back(
            calibrationTargets_.at(index).target, std::move(calibrationGazeSamples_.at(index))
        );
    }
    calibrationTargets_.clear();
    calibrationGazeSamples_.clear();
    resetEstimates();

    if (!fittedModel)
    {
        return false;
    }

    fittedModel->setGazeRange(EyeGazeDirection::fitRange(gazeTargets));
    calibrationModel_ = *fittedModel;
    driftCorrection_.reset();
    gazeDirection_.applyRange(calibrationModel_.gazeRange());
    return true;
}

void EyeTrackingDetector::cancelCalibration()
{
    calibrationActive_ = false;
    calibrationTargetIndex_.reset();
    calibrationTargetSetAt_.reset();
    calibrationTargets_.clear();
    calibrationGazeSamples_.clear();
    resetEstimates();
    lastCalibrationDiagnostics_ = {};
}

void EyeTrackingDetector::clearCalibration()
{
    cancelCalibration();
    calibrationModel_ = {};
    driftCorrection_.reset();
    gazeDirection_.applyRange(std::nullopt);
}

auto EyeTrackingDetector::correctDrift(
    float x, float y, Clock::time_point now
) -> bool
{
    if (calibrationActive_ || !calibrationModel_.isValid() || !std::isfinite(x) ||
        !std::isfinite(y) || x < 0.0F || x > 1.0F || y < 0.0F || y > 1.0F)
    {
        return false;
    }

    std::vector<float> horizontal;
    std::vector<float> vertical;
    for (auto const& estimate : recentEstimates_)
    {
        if (now - estimate.time <= DRIFT_ESTIMATE_WINDOW && estimate.time <= now)
        {
            horizontal.push_back(estimate.point.x);
            vertical.push_back(estimate.point.y);
        }
    }
    if (horizontal.size() < MINIMUM_DRIFT_ESTIMATES)
    {
        return false;
    }

    auto const median = [](std::vector<float>& values) -> float {
        auto const middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
        std::ranges::nth_element(values, middle);
        return *middle;
    };
    driftCorrection_.addSample({median(horizontal), median(vertical)}, {x, y}, now);
    gazeFilter_.reset();
    return true;
}

void EyeTrackingDetector::resetDriftCorrection()
{
    driftCorrection_.reset();
    gazeFilter_.reset();
}

auto EyeTrackingDetector::extractFeatures(
    const cv::Mat& frame, EyeObservation& observation, EyeTrackingStatus& status, float& quality
) -> std::optional<EyeTrackingFeatures>
{
    status = EyeTrackingStatus::FaceUnavailable;
    quality = 0.0F;
    landmarkProvider_->loadImageToInput(toBgr(frame));
    landmarkProvider_->runInference();
    if (landmarkProvider_->getFaceRoi().empty())
    {
        return std::nullopt;
    }

    auto const leftIris = landmarkProvider_->getAllEyeLandmarks(true, true);
    auto const rightIris = landmarkProvider_->getAllEyeLandmarks(false, true);
    auto const leftContour = landmarkProvider_->getAllEyeLandmarks(true, false);
    auto const rightContour = landmarkProvider_->getAllEyeLandmarks(false, false);
    status = EyeTrackingStatus::LowQuality;
    if (leftIris.size() != IRIS_LANDMARK_COUNT || rightIris.size() != IRIS_LANDMARK_COUNT ||
        leftContour.size() != EYE_CONTOUR_LANDMARK_COUNT ||
        rightContour.size() != EYE_CONTOUR_LANDMARK_COUNT ||
        landmarkProvider_->getEyeRoi(true).empty() || landmarkProvider_->getEyeRoi(false).empty())
    {
        return std::nullopt;
    }

    auto const landmark2d = [this](int index) -> cv::Point2f {
        return landmarkProvider_->getFaceLandmarkAt(index);
    };
    auto const landmark3d = [this](int index) -> cv::Point3f {
        return landmarkProvider_->getFaceLandmark3DAt(index);
    };

    double const leftEar = eyeAspectRatio(
        landmark2d(362),
        landmark2d(263),
        landmark2d(386),
        landmark2d(374),
        landmark2d(387),
        landmark2d(373)
    );
    double const rightEar = eyeAspectRatio(
        landmark2d(33),
        landmark2d(133),
        landmark2d(159),
        landmark2d(145),
        landmark2d(158),
        landmark2d(153)
    );
    auto const plausibleEar = [](double ear) -> bool {
        return std::isfinite(ear) && ear > 0.0 && ear <= MAXIMUM_EYE_ASPECT_RATIO;
    };
    if (!plausibleEar(leftEar) || !plausibleEar(rightEar))
    {
        return std::nullopt;
    }
    double const leftOpening = contourAspectRatio(leftContour);
    double const rightOpening = contourAspectRatio(rightContour);
    if (!plausibleEar(leftOpening) || !plausibleEar(rightOpening))
    {
        return std::nullopt;
    }
    observation.aspectRatios = std::pair{leftOpening, rightOpening};

    auto const head = estimateHeadPose(landmark3d);
    if (!head)
    {
        return std::nullopt;
    }

    double const imageEyeSpan = cv::norm(landmark2d(LEFT_EYE.outer) - landmark2d(RIGHT_EYE.outer));
    auto const visibilityOf = [&landmark2d](EyeCorners corners, double width) -> double {
        return cv::norm(landmark2d(corners.outer) - landmark2d(corners.inner)) / width;
    };
    double const focalLength =
        FOCAL_LENGTH_RATIO * static_cast<double>(std::max(frame.cols, frame.rows));
    auto const minimumFrameDimension = static_cast<double>(std::min(frame.cols, frame.rows));
    if (!std::isfinite(imageEyeSpan) || imageEyeSpan < minimumFrameDimension * 0.025 ||
        cv::norm(landmark3d(LEFT_EYE.outer) - landmark3d(RIGHT_EYE.outer)) < 2.0)
    {
        return std::nullopt;
    }

    auto const leftIrisOffset = contourOffset(
        landmark2d(LEFT_EYE.inner), landmark2d(LEFT_EYE.outer), leftContour, leftIris.at(0)
    );
    auto const rightIrisOffset = contourOffset(
        landmark2d(RIGHT_EYE.outer), landmark2d(RIGHT_EYE.inner), rightContour, rightIris.at(0)
    );
    auto const leftLidOffset = contourOffset(
        landmark2d(LEFT_EYE.inner),
        landmark2d(LEFT_EYE.outer),
        leftContour,
        upperLidCenter(leftContour)
    );
    auto const rightLidOffset = contourOffset(
        landmark2d(RIGHT_EYE.outer),
        landmark2d(RIGHT_EYE.inner),
        rightContour,
        upperLidCenter(rightContour)
    );
    if (leftIrisOffset && rightIrisOffset && leftLidOffset && rightLidOffset)
    {
        observation.gaze = EyeGazeSample{
            .eyeX = HORIZONTAL_GAZE_SIGN * (leftIrisOffset->x + rightIrisOffset->x) * 0.5,
            .eyeY = (leftLidOffset->y + rightLidOffset->y) * 0.5,
            .headX = HORIZONTAL_GAZE_SIGN * head->yaw,
            .headY = head->pitch,
        };
    }

    struct EyeInput
    {
        EyeCorners corners;
        cv::Point2f iris;
        const std::vector<cv::Point2f>* contour;
    };
    cv::Vec3d direction;
    cv::Vec3d eyeballs;
    double eyeAngle = 0.0;
    double totalWeight = 0.0;
    std::size_t eyeCount = 0;
    for (auto const& eye : {
             EyeInput{.corners = LEFT_EYE, .iris = leftIris.at(0), .contour = &leftContour},
             EyeInput{.corners = RIGHT_EYE, .iris = rightIris.at(0), .contour = &rightContour},
         })
    {
        auto const outer = landmark3d(eye.corners.outer);
        auto const inner = landmark3d(eye.corners.inner);
        auto const eyeball = measureEyeball(
            *head,
            outer,
            inner,
            eye.contour->at(CONTOUR_CORNER_1),
            eye.contour->at(CONTOUR_CORNER_2)
        );
        if (!eyeball)
        {
            continue;
        }
        eyeballs += head->toImage(eyeball->center);
        ++eyeCount;
        auto const gaze = estimateEyeGaze(*head, *eyeball, eye.iris);
        double const visibility = visibilityOf(eye.corners, cv::norm(cv::Vec3f(outer - inner)));
        if (!gaze || !std::isfinite(visibility) || visibility < MINIMUM_EYE_VISIBILITY)
        {
            continue;
        }
        direction += gaze->direction * visibility;
        eyeAngle += gaze->inHeadAngle * visibility;
        totalWeight += visibility;
    }
    double const directionLength = cv::norm(direction);
    if (totalWeight <= 0.0 || eyeCount == 0 || !std::isfinite(directionLength) ||
        directionLength <= 0.0)
    {
        return std::nullopt;
    }
    direction *= 1.0 / directionLength;
    eyeballs *= 1.0 / static_cast<double>(eyeCount);

    EyeTrackingFeatures const features{
        .eyeX = yawOf(direction) - head->yaw,
        .eyeY = pitchOf(direction) - head->pitch,
        .headX = head->yaw,
        .headY = head->pitch,
        .rayX = (eyeballs(0) - (frame.cols / 2.0)) / focalLength,
        .rayY = (eyeballs(1) - (frame.rows / 2.0)) / focalLength,
        .scale = head->scale / static_cast<double>(frame.cols),
    };
    if (!std::isfinite(features.eyeX) || !std::isfinite(features.eyeY) ||
        !std::isfinite(features.rayX) || !std::isfinite(features.rayY) ||
        !std::isfinite(features.scale))
    {
        return std::nullopt;
    }

    quality =
        qualityOf(eyeAngle / totalWeight, leftEar, rightEar, imageEyeSpan, minimumFrameDimension);
    status = EyeTrackingStatus::Valid;
    return features;
}

auto EyeTrackingDetector::calibrationProgress() const -> EyeTrackingCalibrationProgress
{
    EyeTrackingCalibrationProgress progress;
    progress.targetCount = static_cast<std::uint32_t>(calibrationTargets_.size());
    progress.requiredSamplesPerTarget = static_cast<std::uint32_t>(GAZE_MINIMUM_SAMPLES_PER_TARGET);
    for (auto const& target : calibrationTargets_)
    {
        if (target.samples.size() >= GAZE_MINIMUM_SAMPLES_PER_TARGET)
        {
            ++progress.targetsWithEnoughSamples;
        }
    }
    if (calibrationTargetIndex_ && *calibrationTargetIndex_ < calibrationTargets_.size())
    {
        progress.samplesForCurrentTarget = static_cast<std::uint32_t>(
            calibrationTargets_.at(*calibrationTargetIndex_).samples.size()
        );
    }
    return progress;
}

auto EyeTrackingDetector::calibrationDiagnostics() const -> const EyeTrackingCalibrationDiagnostics&
{
    return lastCalibrationDiagnostics_;
}

auto EyeTrackingDetector::saveCalibrationProfile(
    const std::string& path
) const -> bool
{
    return calibrationModel_.save(path);
}

auto EyeTrackingDetector::loadCalibrationProfile(
    const std::string& path
) -> bool
{
    EyeTrackingCalibrationModel loadedModel;

    if (!loadedModel.load(path))
    {
        return false;
    }

    calibrationModel_ = loadedModel;
    calibrationActive_ = false;
    calibrationTargets_.clear();
    calibrationGazeSamples_.clear();
    calibrationTargetIndex_.reset();
    calibrationTargetSetAt_.reset();
    resetEstimates();
    driftCorrection_.reset();
    gazeDirection_.applyRange(calibrationModel_.gazeRange());
    lastCalibrationDiagnostics_ = {};

    return true;
}

void EyeTrackingDetector::close() {}
