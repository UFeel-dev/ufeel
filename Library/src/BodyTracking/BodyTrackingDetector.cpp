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
constexpr auto SEARCH_TIME = std::chrono::seconds(3);
constexpr auto IDLE_CHECK_INTERVAL = std::chrono::milliseconds(100);
constexpr float IMAGE_MINIMUM_CUTOFF = 0.05F;
constexpr float IMAGE_BETA = 80.0F;
constexpr float WORLD_MINIMUM_CUTOFF = 0.1F;
constexpr float WORLD_BETA = 40.0F;
constexpr float VISIBILITY_WEIGHT = 0.25F;
constexpr float FOLLOWED_FACE_SCALE = 2.0F;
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

[[nodiscard]] auto followedArea(
    const cv::Rect2f& face, const cv::Size& frame
) -> cv::Rect2f
{
    cv::Size2f const size(face.width * FOLLOWED_FACE_SCALE, face.height * FOLLOWED_FACE_SCALE);
    cv::Point2f const corner(
        face.x + ((face.width - size.width) * 0.5F), face.y + ((face.height - size.height) * 0.5F)
    );
    auto const width = static_cast<float>(frame.width);
    auto const height = static_cast<float>(frame.height);
    return {corner.x * width, corner.y * height, size.width * width, size.height * height};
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
    auto const& nose = observation->image.at(ufeel::internal::body::NOSE);
    head_ = {nose.x, nose.y};
    smooth(*observation, now);
    BodyTrackingResult result{
        .status = BodyTrackingStatus::Valid,
        .body = ufeel::internal::describeBody(*observation, frame.size()),
    };
    result.body.trackedSeconds = trackedSeconds_;
    return result;
}

void BodyTrackingDetector::follow(
    const std::optional<cv::Rect2f>& face
)
{
    followed_ = face;
}

auto BodyTrackingDetector::observe(
    const cv::Mat& frame, Clock::time_point now
) -> std::optional<ufeel::internal::BodyObservation>
{
    if (region_ && checkedAt_ && now - *checkedAt_ < CHECK_INTERVAL)
    {
        auto observation = models_->landmarks(frame, *region_);
        if (isPresent(observation))
        {
            return observation;
        }
        region_.reset();
    }

    bool const isSearching = region_ || (seenAt_ && now - *seenAt_ <= SEARCH_TIME);
    if (!isSearching && checkedAt_ && now - *checkedAt_ < IDLE_CHECK_INTERVAL)
    {
        return std::nullopt;
    }

    auto const bodies = models_->detectBodies(frame);
    checkedAt_ = now;
    auto followedBody = bodies.end();
    if (followed_)
    {
        auto const area = followedArea(*followed_, frame.size());
        followedBody = std::ranges::find_if(
            bodies, [&area](const ufeel::internal::BodyDetection& body) -> bool {
                return area.contains((body.box.tl() + body.box.br()) * 0.5F);
            }
        );
        if (region_ && followedBody != bodies.end() && !area.contains(head_))
        {
            region_.reset();
            seenAt_.reset();
        }
    }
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

    auto const chosen =
        followedBody != bodies.end()
            ? followedBody
            : std::ranges::max_element(
                  bodies, {}, [](const ufeel::internal::BodyDetection& body) -> float {
                      return regionOf(body).size;
                  }
              );
    if (chosen == bodies.end())
    {
        return std::nullopt;
    }
    auto observation = models_->landmarks(frame, regionOf(*chosen));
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
