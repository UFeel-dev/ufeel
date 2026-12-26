#ifndef BODYTRACKING_BODYTRACKINGDETECTOR_HPP
#define BODYTRACKING_BODYTRACKINGDETECTOR_HPP

#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyRegion.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Inference/OneEuroFilter.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace cv
{

class Mat;

} // namespace cv

namespace ufeel::internal
{

class BodyModels
{
public:

    BodyModels() = default;
    virtual ~BodyModels() = default;
    BodyModels(const BodyModels&) = delete;
    auto operator=(const BodyModels&) -> BodyModels& = delete;
    BodyModels(BodyModels&&) = delete;
    auto operator=(BodyModels&&) -> BodyModels& = delete;

    [[nodiscard]] virtual auto detectBodies(const cv::Mat& frame) -> std::vector<BodyDetection> = 0;
    [[nodiscard]] virtual auto landmarks(const cv::Mat& frame, const CropRegion& region)
        -> std::optional<BodyObservation> = 0;
};

} // namespace ufeel::internal

class BodyTrackingDetector
{
public:

    using Clock = std::chrono::steady_clock;

    explicit BodyTrackingDetector(const std::string& modelDirectory);
    explicit BodyTrackingDetector(std::unique_ptr<ufeel::internal::BodyModels> models);
    ~BodyTrackingDetector();

    BodyTrackingDetector(const BodyTrackingDetector&) = delete;
    auto operator=(const BodyTrackingDetector&) -> BodyTrackingDetector& = delete;
    BodyTrackingDetector(BodyTrackingDetector&&) = delete;
    auto operator=(BodyTrackingDetector&&) -> BodyTrackingDetector& = delete;

    auto process(const cv::Mat& frame, Clock::time_point now = Clock::now()) -> BodyTrackingResult;
    /** Prefers the body with this face (normalized) while several are visible. */
    void follow(const std::optional<cv::Rect2f>& face);

private:

    [[nodiscard]] auto observe(const cv::Mat& frame, Clock::time_point now)
        -> std::optional<ufeel::internal::BodyObservation>;
    void smooth(ufeel::internal::BodyObservation& observation, Clock::time_point now);

    std::unique_ptr<ufeel::internal::BodyModels> models_;
    std::optional<ufeel::internal::CropRegion> region_;
    std::optional<cv::Rect2f> followed_;
    cv::Point2f head_;
    ufeel::internal::PointSmoother<BODY_LANDMARK_COUNT> imageSmoother_;
    ufeel::internal::PointSmoother<BODY_LANDMARK_COUNT> worldSmoother_;
    std::optional<std::array<float, BODY_LANDMARK_COUNT>> visibility_;
    std::optional<Clock::time_point> seenAt_;
    std::optional<Clock::time_point> checkedAt_;
    float trackedSeconds_ = 0.0F;
};

#endif // BODYTRACKING_BODYTRACKINGDETECTOR_HPP
