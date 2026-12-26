#ifndef EYETRACKING_EYETRACKINGDETECTOR_HPP
#define EYETRACKING_EYETRACKINGDETECTOR_HPP

#include "EyeTracking/EyeAnatomy.hpp"
#include "EyeTracking/EyeBlinkTracker.hpp"
#include "EyeTracking/EyeGazeDirection.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDriftCorrection.hpp"
#include "EyeTracking/EyeTrackingFilter.hpp"
#include "Utils/FrameChecker.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cv
{

class Mat;

} // namespace cv

namespace ufeel::internal
{

class EyeTrackingLandmarkProvider
{
public:

    EyeTrackingLandmarkProvider() = default;
    virtual ~EyeTrackingLandmarkProvider() = default;
    EyeTrackingLandmarkProvider(const EyeTrackingLandmarkProvider&) = delete;
    auto operator=(const EyeTrackingLandmarkProvider&) -> EyeTrackingLandmarkProvider& = delete;
    EyeTrackingLandmarkProvider(EyeTrackingLandmarkProvider&&) = delete;
    auto operator=(EyeTrackingLandmarkProvider&&) -> EyeTrackingLandmarkProvider& = delete;

    virtual void loadImageToInput(const cv::Mat& frame) = 0;
    virtual void runInference() = 0;
    virtual void resetTracking() {}
    virtual void follow(
        const std::optional<cv::Rect2f>& /*face*/
    )
    {
    }
    [[nodiscard]] virtual auto getFaceRoi() const -> cv::Rect = 0;
    [[nodiscard]] virtual auto getAllEyeLandmarks(bool leftEye, bool iris) const
        -> std::vector<cv::Point2f> = 0;
    [[nodiscard]] virtual auto getEyeRoi(bool leftEye) const -> cv::Rect = 0;
    [[nodiscard]] virtual auto getFaceLandmarkAt(int index) const -> cv::Point2f = 0;
    [[nodiscard]] virtual auto getFaceLandmark3DAt(int index) const -> cv::Point3f = 0;
};

} // namespace ufeel::internal

enum class EyeTrackingStatus : std::uint8_t
{
    NotCalibrated = 0,
    FaceUnavailable = 1,
    LowQuality = 3,
    Calibrating = 4,
    Valid = 5,
    Disabled = 6,
    FrameUnavailable = 7,
};

struct EyeTrackingResult
{
    float x = 0;
    float y = 0;
    float recordedX = 0;
    float recordedY = 0;
    float confidence = 0;
    uint32_t directions = 0;
    EyeTrackingStatus status = EyeTrackingStatus::NotCalibrated;
    float gazeX = 0;
    float gazeY = 0;
    float leftOpenness = 0;
    float rightOpenness = 0;
    uint32_t eyeState = 0;
    uint32_t blinkCount = 0;
    float eyesClosedSeconds = 0;
};

enum EyeStateFlags : std::uint8_t // NOLINT(cppcoreguidelines-use-enum-class): bit flags mirrored
                                  // by the public C API.
{
    EyeStateTracked = 1U << 0U,
    EyeStateLeftClosed = 1U << 1U,
    EyeStateRightClosed = 1U << 2U,
};

enum EyeTrackingDirectionFlags : std::uint8_t // NOLINT(cppcoreguidelines-use-enum-class): unscoped
                                              // bit flags are part of the existing public API.
{
    EyeTrackingLeft = 1U << 0U,
    EyeTrackingRight = 1U << 1U,
    EyeTrackingUp = 1U << 2U,
    EyeTrackingDown = 1U << 3U,
    EyeTrackingCenter = 1U << 4U,
};

class EyeTrackingDetector
{
public:

    using Clock = std::chrono::steady_clock;

    explicit EyeTrackingDetector(const std::string& modelDirectory);
    explicit EyeTrackingDetector(
        std::unique_ptr<ufeel::internal::EyeTrackingLandmarkProvider> landmarkProvider
    );
    ~EyeTrackingDetector();

    EyeTrackingDetector(const EyeTrackingDetector&) = delete;
    auto operator=(const EyeTrackingDetector&) -> EyeTrackingDetector& = delete;
    EyeTrackingDetector(EyeTrackingDetector&&) = delete;
    auto operator=(EyeTrackingDetector&&) -> EyeTrackingDetector& = delete;

    auto process(const cv::Mat& frame, Clock::time_point now = Clock::now()) -> EyeTrackingResult;
    /** Prefers the face at this place (normalized) while several are visible. */
    void follow(const std::optional<cv::Rect2f>& face);
    [[nodiscard]] auto preview(const cv::Mat& frame, Clock::time_point now = Clock::now())
        -> EyeTrackingResult;
    void toggleEyeTrackingDetection(bool state);
    void setHeadWeight(float weight);
    void close();
    void beginCalibration();
    [[nodiscard]] auto setCalibrationTarget(float x, float y, Clock::time_point now = Clock::now())
        -> bool;
    [[nodiscard]] auto finishCalibration() -> bool;
    void cancelCalibration();
    void clearCalibration();
    [[nodiscard]] auto calibrationProgress() const -> EyeTrackingCalibrationProgress;
    [[nodiscard]] auto calibrationDiagnostics() const -> const EyeTrackingCalibrationDiagnostics&;
    [[nodiscard]] auto correctDrift(float x, float y, Clock::time_point now = Clock::now()) -> bool;
    void resetDriftCorrection();
    [[nodiscard]] auto saveCalibrationProfile(const std::string& path) const -> bool;
    [[nodiscard]] auto loadCalibrationProfile(const std::string& path) -> bool;

private:

    struct FrameObservation
    {
        EyeTrackingStatus status = EyeTrackingStatus::FaceUnavailable;
        std::optional<std::pair<double, double>> aspectRatios;
        std::optional<FaceObservation> face;
        float detailQuality = 0.0F;
    };

    struct CalibrationPoint
    {
        cv::Point2f target;
        std::vector<FaceObservation> observations;
    };

    struct RecentEstimate
    {
        cv::Point2f point;
        Clock::time_point time;
    };

    struct TrackingState
    {
        std::vector<CalibrationPoint> calibrationPoints;
        EyeAnatomyTracker anatomyTracker;
        std::optional<Clock::time_point> lastFaceTime;
        EyeTrackingFilter gazeFilter;
        std::deque<RecentEstimate> recentEstimates;
        EyeBlinkTracker blinkTracker;
        EyeGazeDirection gazeDirection;
        std::optional<EyeTrackingResult> heldResult;
        EyeTrackingResult result;
    };

    [[nodiscard]] auto trackingState() const -> TrackingState;
    void restoreTrackingState(TrackingState state);

    [[nodiscard]] auto processFrame(const cv::Mat& frame, Clock::time_point now)
        -> EyeTrackingResult;
    [[nodiscard]] auto observe(const cv::Mat& frame) -> FrameObservation;
    void forgetPlayerAfterAbsence(Clock::time_point now);
    [[nodiscard]] auto statusWithoutPosition() const -> EyeTrackingStatus;
    void recordEstimate(cv::Point2f estimate, Clock::time_point now);
    void resetTracking();
    void resetEstimates();
    void forgetFrame();

    bool processEnable_ = true;
    bool calibrationActive_ = false;
    std::optional<std::size_t> calibrationTargetIndex_;
    std::optional<Clock::time_point> calibrationTargetSetAt_;
    std::vector<CalibrationPoint> calibrationPoints_;
    EyeAnatomyTracker anatomyTracker_;
    std::optional<Clock::time_point> lastFaceTime_;
    EyeTrackingCalibrationModel calibrationModel_;
    EyeTrackingFilter gazeFilter_;
    EyeTrackingDriftCorrection driftCorrection_;
    std::deque<RecentEstimate> recentEstimates_;
    EyeBlinkTracker blinkTracker_;
    EyeGazeDirection gazeDirection_;
    std::optional<EyeTrackingResult> heldResult_;
    EyeTrackingResult result_;

    EyeTrackingCalibrationDiagnostics lastCalibrationDiagnostics_{};

    std::unique_ptr<ufeel::internal::EyeTrackingLandmarkProvider> landmarkProvider_;

    FrameChecker<EyeTrackingResult> frameChecker_;
};

#endif // EYETRACKING_EYETRACKINGDETECTOR_HPP
