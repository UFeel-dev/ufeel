#ifndef HANDTRACKING_HANDTRACKINGDETECTOR_HPP
#define HANDTRACKING_HANDTRACKINGDETECTOR_HPP

#include "HandTracking/HandGestureModel.hpp"
#include "HandTracking/HandInteraction.hpp"
#include "HandTracking/HandLandmarkModel.hpp"
#include "HandTracking/HandRegion.hpp"
#include "HandTracking/HandSmoother.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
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

class HandModels
{
public:

    HandModels() = default;
    virtual ~HandModels() = default;
    HandModels(const HandModels&) = delete;
    auto operator=(const HandModels&) -> HandModels& = delete;
    HandModels(HandModels&&) = delete;
    auto operator=(HandModels&&) -> HandModels& = delete;

    [[nodiscard]] virtual auto detectPalms(const cv::Mat& frame) -> std::vector<PalmDetection> = 0;
    [[nodiscard]] virtual auto landmarks(const cv::Mat& frame, const CropRegion& region)
        -> std::optional<HandObservation> = 0;
    [[nodiscard]] virtual auto gestures(const HandObservation& hand, cv::Size frameSize)
        -> HandGestureScores = 0;
};

} // namespace ufeel::internal

class HandTrackingDetector
{
public:

    using Clock = std::chrono::steady_clock;

    explicit HandTrackingDetector(const std::string& modelDirectory);
    explicit HandTrackingDetector(std::unique_ptr<ufeel::internal::HandModels> models);
    ~HandTrackingDetector();

    HandTrackingDetector(const HandTrackingDetector&) = delete;
    auto operator=(const HandTrackingDetector&) -> HandTrackingDetector& = delete;
    HandTrackingDetector(HandTrackingDetector&&) = delete;
    auto operator=(HandTrackingDetector&&) -> HandTrackingDetector& = delete;

    auto process(const cv::Mat& frame, Clock::time_point now = Clock::now()) -> HandTrackingResult;

    [[nodiscard]] auto setMaxHands(int count) -> bool;
    [[nodiscard]] auto maxHands() const -> int;

    [[nodiscard]] auto setPointerArea(const HandPointerArea& area) -> bool;
    [[nodiscard]] auto pointerArea() const -> HandPointerArea;

private:

    struct TrackedHand
    {
        std::int32_t id = 0;
        ufeel::internal::CropRegion region;
        ufeel::internal::HandObservation observation;
        ufeel::internal::HandSmoother smoother;
        ufeel::internal::HandInteraction interaction;
        float rightHandScore = 0.5F;
        std::size_t observations = 0;
        Clock::time_point seenAt;
        Clock::time_point updatedAt;
    };

    void trackHands(const cv::Mat& frame, Clock::time_point now);
    void detectHands(const cv::Mat& frame, Clock::time_point now);
    [[nodiscard]] auto
    observeNewHand(const cv::Mat& frame, const ufeel::internal::CropRegion& region)
        -> std::optional<ufeel::internal::HandObservation>;
    [[nodiscard]] auto overlapsTrackedHand(const cv::Rect2f& box) const -> bool;
    void addHand(const ufeel::internal::HandObservation& observation, Clock::time_point now);
    static void observe(
        TrackedHand& hand,
        const ufeel::internal::HandObservation& observation,
        Clock::time_point now
    );
    [[nodiscard]] auto describe(TrackedHand& hand, cv::Size frameSize, Clock::time_point now)
        -> Hand;

    std::unique_ptr<ufeel::internal::HandModels> models_;
    std::vector<TrackedHand> hands_;
    std::vector<TrackedHand> lost_;
    std::int32_t nextId_ = 1;
    int maxHands_ = static_cast<int>(HAND_MAX_COUNT);
    HandPointerArea pointerArea_;
    std::optional<Clock::time_point> lastDetection_;
    std::optional<Clock::time_point> seenAt_;
    std::optional<Clock::time_point> processedAt_;
};

#endif // HANDTRACKING_HANDTRACKINGDETECTOR_HPP
