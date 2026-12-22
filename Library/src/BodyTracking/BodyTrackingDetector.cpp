#include "BodyTracking/BodyTrackingDetector.hpp"

#include "BodyTracking/BodyDetectionModel.hpp"
#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyPose.hpp"
#include "BodyTracking/BodyRegion.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr float MINIMUM_PRESENCE = 0.5F;
constexpr float SAME_BODY_OVERLAP = 0.2F;
constexpr auto CHECK_INTERVAL = std::chrono::seconds(1);
constexpr auto LOST_GRACE = std::chrono::milliseconds(400);
constexpr float IMAGE_MINIMUM_CUTOFF = 0.05F;
constexpr float IMAGE_BETA = 80.0F;
constexpr float WORLD_MINIMUM_CUTOFF = 0.1F;
constexpr float WORLD_BETA = 40.0F;
constexpr float VISIBILITY_WEIGHT = 0.25F;
constexpr std::size_t HIPS_KEYPOINT = 0;
constexpr std::size_t HEAD_KEYPOINT = 1;

class TfLiteBodyModels final : public ufeel::internal::BodyModels
{
public:

    explicit TfLiteBodyModels(
        const std::string& modelDirectory
    )
        : bodies_(modelDirectory)
        , landmarks_(modelDirectory)
    {
    }

    auto detectBodies(
        const cv::Mat& frame
    ) -> std::vector<ufeel::internal::BodyDetection> override
    {
        return bodies_.detect(frame);
    }

    auto landmarks(
        const cv::Mat& frame, const ufeel::internal::CropRegion& region
    ) -> std::optional<ufeel::internal::BodyObservation> override
    {
        return landmarks_.run(frame, region);
    }

private:

    ufeel::internal::BodyDetectionModel bodies_;
    ufeel::internal::BodyLandmarkModel landmarks_;
};

[[nodiscard]] auto regionOf(
    const ufeel::internal::BodyDetection& body
) -> ufeel::internal::CropRegion
{
    return ufeel::internal::regionAround(
        body.keypoints.at(HIPS_KEYPOINT), body.keypoints.at(HEAD_KEYPOINT)
    );
}

[[nodiscard]] auto overlaps(
    const ufeel::internal::CropRegion& first, const ufeel::internal::CropRegion& second
) -> bool
{
    return ufeel::internal::intersectionOverUnion(first.boundingRect(), second.boundingRect()) >=
           SAME_BODY_OVERLAP;
}

[[nodiscard]] auto isPresent(
    const std::optional<ufeel::internal::BodyObservation>& observation
) -> bool
{
    // ! the model can keep a high presence on an empty region
    return observation && observation->presence >= MINIMUM_PRESENCE &&
           std::max(
               observation->visibility.at(ufeel::internal::body::LEFT_SHOULDER),
               observation->visibility.at(ufeel::internal::body::RIGHT_SHOULDER)
           ) >= ufeel::internal::VISIBLE;
}

} // namespace

BodyTrackingDetector::BodyTrackingDetector(
    const std::string& modelDirectory
)
    : BodyTrackingDetector(std::make_unique<TfLiteBodyModels>(modelDirectory + "/BodyTracking"))
{
}

BodyTrackingDetector::BodyTrackingDetector(
    std::unique_ptr<ufeel::internal::BodyModels> models
)
    : models_(std::move(models))
    , imageSmoother_(IMAGE_MINIMUM_CUTOFF, IMAGE_BETA)
    , worldSmoother_(WORLD_MINIMUM_CUTOFF, WORLD_BETA)
{
    if (!models_)
    {
        throw std::invalid_argument("Body tracking needs its models.");
    }
}

BodyTrackingDetector::~BodyTrackingDetector() = default;

auto BodyTrackingDetector::process(
    const cv::Mat& frame, Clock::time_point now
) -> BodyTrackingResult
{
    if (frame.empty())
    {
        return {.status = BodyTrackingStatus::FrameUnavailable};
    }

    auto observation = observe(frame, now);
    if (!observation)
    {
        region_.reset();
        return {};
    }

    region_ = observation->next;
    smooth(*observation, now);
    BodyTrackingResult result{
        .status = BodyTrackingStatus::Valid,
        .body = ufeel::internal::describeBody(*observation, frame.size()),
    };
    result.body.trackedSeconds = trackedSeconds_;
    return result;
}

auto BodyTrackingDetector::observe(
    const cv::Mat& frame, Clock::time_point now
) -> std::optional<ufeel::internal::BodyObservation>
{
    if (region_ && now - checkedAt_ < CHECK_INTERVAL)
    {
        auto observation = models_->landmarks(frame, *region_);
        if (isPresent(observation))
        {
            return observation;
        }
        region_.reset();
    }

    auto const bodies = models_->detectBodies(frame);
    checkedAt_ = now;
    if (region_ && (bodies.empty() || std::ranges::any_of(bodies, [this](const auto& body) -> bool {
                        return overlaps(regionOf(body), *region_);
                    })))
    {
        auto observation = models_->landmarks(frame, *region_);
        if (isPresent(observation))
        {
            return observation;
        }
    }
    else if (region_)
    {
        seenAt_.reset();
    }

    auto const closest = std::ranges::max_element(
        bodies, {}, [](const ufeel::internal::BodyDetection& body) -> float {
            return regionOf(body).size;
        }
    );
    if (closest == bodies.end())
    {
        return std::nullopt;
    }
    auto observation = models_->landmarks(frame, regionOf(*closest));
    return isPresent(observation) ? observation : std::nullopt;
}

void BodyTrackingDetector::smooth(
    ufeel::internal::BodyObservation& observation, Clock::time_point now
)
{
    if (!seenAt_ || now - *seenAt_ > LOST_GRACE)
    {
        imageSmoother_.reset();
        worldSmoother_.reset();
        visibility_.reset();
        trackedSeconds_ = 0.0F;
        seenAt_ = now;
    }
    float const seconds = std::chrono::duration<float>(now - *seenAt_).count();
    seenAt_ = now;
    trackedSeconds_ += seconds;

    float const size = observation.next.size;
    imageSmoother_.smooth(observation.image, seconds, size > 1.0F ? 1.0F / size : 1.0F);
    worldSmoother_.smooth(observation.world, seconds);
    if (visibility_)
    {
        for (std::size_t index = 0; index < BODY_LANDMARK_COUNT; ++index)
        {
            float const previous = visibility_->at(index);
            auto& value = observation.visibility.at(index);
            value = previous + (VISIBILITY_WEIGHT * (value - previous));
        }
    }
    visibility_ = observation.visibility;
}
