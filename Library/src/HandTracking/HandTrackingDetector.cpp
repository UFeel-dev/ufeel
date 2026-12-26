#include "HandTracking/HandTrackingDetector.hpp"

#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandGestureModel.hpp"
#include "HandTracking/HandInteraction.hpp"
#include "HandTracking/HandLandmarkModel.hpp"
#include "HandTracking/HandRegion.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "HandTracking/PalmDetectionModel.hpp"
#include "Inference/CropRegion.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr float MINIMUM_PRESENCE = 0.5F;
constexpr float MINIMUM_TRACKED_PRESENCE = 0.35F;
constexpr float DUPLICATE_OVERLAP = 0.5F;
constexpr auto DETECTION_INTERVAL = std::chrono::milliseconds(100);
constexpr auto LOST_GRACE = std::chrono::milliseconds(400);
constexpr auto SEARCH_TIME = std::chrono::seconds(3);
constexpr auto PAUSE = std::chrono::seconds(1);
constexpr float REACH_PER_SECOND = 12.0F;
constexpr float MINIMUM_HANDEDNESS_WEIGHT = 0.1F;

class TfLiteHandModels final : public ufeel::internal::HandModels
{
public:

    explicit TfLiteHandModels(
        const std::string& modelDirectory
    )
        : palms_(modelDirectory)
        , landmarks_(modelDirectory)
        , gestures_(modelDirectory)
    {
    }

    auto detectPalms(
        const cv::Mat& frame
    ) -> std::vector<ufeel::internal::PalmDetection> override
    {
        return palms_.detect(frame);
    }

    auto landmarks(
        const cv::Mat& frame, const ufeel::internal::CropRegion& region
    ) -> std::optional<ufeel::internal::HandObservation> override
    {
        return landmarks_.run(frame, region);
    }

    auto gestures(
        const ufeel::internal::HandObservation& hand, cv::Size frameSize
    ) -> ufeel::internal::HandGestureScores override
    {
        return gestures_.classify(ufeel::internal::gestureFeatures(hand, frameSize));
    }

private:

    ufeel::internal::PalmDetectionModel palms_;
    ufeel::internal::HandLandmarkModel landmarks_;
    ufeel::internal::HandGestureModel gestures_;
};

[[nodiscard]] auto landmarkBox(
    const ufeel::internal::HandPoints& points
) -> cv::Rect2f
{
    cv::Point2f minimum(std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
    cv::Point2f maximum(std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest());
    for (auto const& point : points)
    {
        minimum = {std::min(minimum.x, point.x), std::min(minimum.y, point.y)};
        maximum = {std::max(maximum.x, point.x), std::max(maximum.y, point.y)};
    }
    return {minimum, maximum};
}

[[nodiscard]] auto center(
    const cv::Rect2f& box
) -> cv::Point2f
{
    return (box.tl() + box.br()) * 0.5F;
}

[[nodiscard]] auto isUnitArea(
    const HandPointerArea& area
) -> bool
{
    return std::isfinite(area.x) && std::isfinite(area.y) && std::isfinite(area.width) &&
           std::isfinite(area.height) && area.x >= 0.0F && area.y >= 0.0F && area.width > 0.0F &&
           area.height > 0.0F && area.x + area.width <= 1.0F && area.y + area.height <= 1.0F;
}

} // namespace

HandTrackingDetector::HandTrackingDetector(
    const std::string& modelDirectory
)
    : HandTrackingDetector(std::make_unique<TfLiteHandModels>(modelDirectory + "/HandTracking"))
{
}

HandTrackingDetector::HandTrackingDetector(
    std::unique_ptr<ufeel::internal::HandModels> models
)
    : models_(std::move(models))
{
    if (!models_)
    {
        throw std::invalid_argument("Hand tracking needs its models.");
    }
}

HandTrackingDetector::~HandTrackingDetector() = default;

auto HandTrackingDetector::process(
    const cv::Mat& frame, Clock::time_point now
) -> HandTrackingResult
{
    if (frame.empty())
    {
        return {.status = HandTrackingStatus::FrameUnavailable};
    }

    if (processedAt_ && now - *processedAt_ > PAUSE)
    {
        hands_.clear();
        lost_.clear();
    }
    processedAt_ = now;

    trackHands(frame, now);
    bool const isSearching =
        !lost_.empty() || (hands_.empty() && seenAt_ && now - *seenAt_ <= SEARCH_TIME);
    if (std::cmp_less(hands_.size(), maxHands_) &&
        (isSearching || !lastDetection_ || now - *lastDetection_ >= DETECTION_INTERVAL))
    {
        detectHands(frame, now);
    }
    if (!hands_.empty())
    {
        seenAt_ = now;
    }
    std::erase_if(lost_, [now](const TrackedHand& hand) -> bool {
        return now - hand.seenAt > LOST_GRACE;
    });

    HandTrackingResult result;
    for (auto& hand : hands_)
    {
        result.hands.push_back(describe(hand, frame.size(), now));
    }
    result.status =
        result.hands.empty() ? HandTrackingStatus::HandUnavailable : HandTrackingStatus::Valid;
    return result;
}

auto HandTrackingDetector::setMaxHands(
    int count
) -> bool
{
    if (count < 1 || std::cmp_greater(count, HAND_MAX_COUNT))
    {
        return false;
    }
    maxHands_ = count;
    while (std::cmp_greater(hands_.size(), maxHands_))
    {
        hands_.pop_back();
    }
    return true;
}

auto HandTrackingDetector::maxHands() const -> int
{
    return maxHands_;
}

auto HandTrackingDetector::setPointerArea(
    const HandPointerArea& area
) -> bool
{
    if (!isUnitArea(area))
    {
        return false;
    }
    pointerArea_ = area;
    return true;
}

auto HandTrackingDetector::pointerArea() const -> HandPointerArea
{
    return pointerArea_;
}

void HandTrackingDetector::trackHands(
    const cv::Mat& frame, Clock::time_point now
)
{
    std::vector<TrackedHand> kept;
    for (auto& hand : hands_)
    {
        auto observation = models_->landmarks(frame, hand.region);
        bool const duplicate =
            observation &&
            std::ranges::any_of(kept, [&observation](const TrackedHand& other) -> bool {
                return ufeel::internal::intersectionOverUnion(
                           landmarkBox(observation->image), landmarkBox(other.observation.image)
                       ) > DUPLICATE_OVERLAP;
            });
        if (observation && observation->presence >= MINIMUM_TRACKED_PRESENCE && !duplicate)
        {
            observe(hand, *observation, now);
            kept.push_back(std::move(hand));
        }
        else
        {
            lost_.push_back(std::move(hand));
        }
    }
    hands_ = std::move(kept);
}

void HandTrackingDetector::detectHands(
    const cv::Mat& frame, Clock::time_point now
)
{
    lastDetection_ = now;
    for (auto const& palm : models_->detectPalms(frame))
    {
        if (std::cmp_greater_equal(hands_.size(), maxHands_))
        {
            return;
        }
        auto const region = ufeel::internal::regionFromPalm(palm);
        if (region.empty() || overlapsTrackedHand(region.boundingRect()))
        {
            continue;
        }
        auto const observation = observeNewHand(frame, region);
        if (observation && !overlapsTrackedHand(landmarkBox(observation->image)))
        {
            addHand(*observation, now);
        }
    }
}

auto HandTrackingDetector::observeNewHand(
    const cv::Mat& frame, const ufeel::internal::CropRegion& region
) -> std::optional<ufeel::internal::HandObservation>
{
    auto observation = models_->landmarks(frame, region);
    if (observation && observation->presence < MINIMUM_PRESENCE)
    {
        auto const refined = ufeel::internal::regionFromLandmarks(observation->image);
        observation = refined.empty() ? std::nullopt : models_->landmarks(frame, refined);
    }
    if (!observation || observation->presence < MINIMUM_PRESENCE)
    {
        return std::nullopt;
    }
    return observation;
}

auto HandTrackingDetector::overlapsTrackedHand(
    const cv::Rect2f& box
) const -> bool
{
    return std::ranges::any_of(hands_, [&box](const TrackedHand& hand) -> bool {
        return ufeel::internal::intersectionOverUnion(box, hand.region.boundingRect()) >
                   DUPLICATE_OVERLAP ||
               ufeel::internal::intersectionOverUnion(box, landmarkBox(hand.observation.image)) >
                   DUPLICATE_OVERLAP;
    });
}

void HandTrackingDetector::addHand(
    const ufeel::internal::HandObservation& observation, Clock::time_point now
)
{
    auto const position = center(landmarkBox(observation.image));
    // ! motion blur hides a fast hand, which shows again farther than its own size
    auto const travel = [&position, now](const TrackedHand& lost) -> float {
        auto const box = landmarkBox(lost.observation.image);
        float const seconds = std::chrono::duration<float>(now - lost.seenAt).count();
        float const reach = std::max(box.width, box.height) * (1.0F + (REACH_PER_SECOND * seconds));
        return static_cast<float>(cv::norm(center(box) - position)) / reach;
    };
    auto const found = std::ranges::min_element(lost_, {}, travel);

    TrackedHand hand;
    if (found != lost_.end() && travel(*found) < 1.0F)
    {
        hand = std::move(*found);
        lost_.erase(found);
    }
    else
    {
        hand.id = nextId_++;
        hand.updatedAt = now;
    }
    observe(hand, observation, now);
    hands_.push_back(std::move(hand));
}

void HandTrackingDetector::observe(
    TrackedHand& hand, const ufeel::internal::HandObservation& observation, Clock::time_point now
)
{
    hand.observation = observation;
    hand.region = ufeel::internal::regionFromLandmarks(observation.image);
    hand.seenAt = now;
    ++hand.observations;
    float const weight =
        std::max(1.0F / static_cast<float>(hand.observations), MINIMUM_HANDEDNESS_WEIGHT);
    hand.rightHandScore += weight * (observation.rightHandScore - hand.rightHandScore);
}

auto HandTrackingDetector::describe(
    TrackedHand& hand, cv::Size frameSize, Clock::time_point now
) -> Hand
{
    float const seconds = std::chrono::duration<float>(now - hand.updatedAt).count();
    hand.updatedAt = now;

    auto smoothed = hand.observation;
    auto const rawBox = landmarkBox(smoothed.image);
    hand.smoother.smooth(
        smoothed.image, smoothed.world, (rawBox.width + rawBox.height) * 0.5F, seconds
    );

    auto const width = static_cast<float>(frameSize.width);
    auto const height = static_cast<float>(frameSize.height);
    auto const box = landmarkBox(smoothed.image);

    Hand result;
    result.id = hand.id;
    result.handedness = hand.rightHandScore >= 0.5F ? Handedness::Right : Handedness::Left;
    result.handednessScore = std::max(hand.rightHandScore, 1.0F - hand.rightHandScore);
    result.presence = smoothed.presence;
    result.box = {
        .x = box.x / width,
        .y = box.y / height,
        .width = box.width / width,
        .height = box.height / height,
    };
    for (std::size_t index = 0; index < HAND_LANDMARK_COUNT; ++index)
    {
        auto const& point = smoothed.image.at(index);
        result.landmarks.at(index) = {
            .x = point.x / width, .y = point.y / height, .z = point.z / width};
        auto const& world = smoothed.world.at(index);
        result.worldLandmarks.at(index) = {.x = world.x, .y = world.y, .z = world.z};
    }

    hand.interaction.update(
        {
            .image = smoothed.image,
            .world = smoothed.world,
            .frameSize = frameSize,
            .gestures = models_->gestures(smoothed, frameSize),
            .seconds = seconds,
        },
        pointerArea_,
        result
    );
    return result;
}
