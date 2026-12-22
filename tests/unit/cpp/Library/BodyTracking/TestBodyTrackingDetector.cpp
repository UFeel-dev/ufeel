#include "BodyTracking/BodyDetectionModel.hpp"
#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyPose.hpp"
#include "BodyTracking/BodyRegion.hpp"
#include "BodyTracking/BodyTrackingDetector.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Library/BodyTracking/Signaller.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"

#include <chrono>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef DATA_PROCESSOR_MODEL_DIR_PATH
#define DATA_PROCESSOR_MODEL_DIR_PATH ""
#endif
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif

using ufeel::internal::BodyDetection;
using ufeel::internal::BodyObservation;
using ufeel::internal::CropRegion;
namespace body = ufeel::internal::body;

namespace
{

[[nodiscard]] auto chest() -> cv::Point2f
{
    return {320.0F, 200.0F};
}

struct Scene
{
    std::vector<BodyObservation> bodies;
    std::vector<BodyObservation> undetected;
    int detections = 0;
};

class FakeBodyModels final : public ufeel::internal::BodyModels
{
public:

    explicit FakeBodyModels(
        Scene& scene
    )
        : scene_(scene)
    {
    }

    auto detectBodies(
        const cv::Mat& /*frame*/
    ) -> std::vector<BodyDetection> override
    {
        ++scene_.detections;
        std::vector<BodyDetection> found;
        for (auto const& observation : scene_.bodies)
        {
            BodyDetection detection;
            auto const& nose = observation.image.at(body::NOSE);
            detection.score = 0.9F;
            detection.box = {nose.x - 20.0F, nose.y - 25.0F, 40.0F, 50.0F};
            detection.keypoints.at(0) = observation.next.center;
            detection.keypoints.at(1) = {nose.x, nose.y};
            found.push_back(detection);
        }
        return found;
    }

    auto landmarks(
        const cv::Mat& /*frame*/, const CropRegion& region
    ) -> std::optional<BodyObservation> override
    {
        for (auto const* group : {&scene_.bodies, &scene_.undetected})
        {
            for (auto const& observation : *group)
            {
                if (cv::norm(observation.next.center - region.center) < region.size * 0.25F)
                {
                    return observation;
                }
            }
        }
        return std::nullopt;
    }

private:

    Scene& scene_;
};

class BodyTrackingDetectorTest : public testing::Test
{
protected:

    auto step(
        int milliseconds = 33
    ) -> BodyTrackingResult
    {
        now_ += std::chrono::milliseconds(milliseconds);
        return detector_.process(frame_, now_);
    }

    void follow(
        const cv::Rect2f& face
    )
    {
        detector_.follow(face);
    }

    Scene scene_{.bodies = {signaller::standing(chest(), 90.0F, 45.0F)}};

private:

    cv::Mat frame_{480, 640, CV_8UC3, cv::Scalar::all(0)};
    BodyTrackingDetector::Clock::time_point now_;
    BodyTrackingDetector detector_{std::make_unique<FakeBodyModels>(scene_)};
};

} // namespace

TEST_F(
    BodyTrackingDetectorTest, DetectsOnceThenFollows
)
{
    for (int frame = 0; frame < 4; ++frame)
    {
        EXPECT_EQ(step().status, BodyTrackingStatus::Valid);
    }

    auto const result = step(100);

    EXPECT_EQ(scene_.detections, 1);
    EXPECT_NEAR(result.body.leftArm.angle, 90.0F, 0.1F);
    EXPECT_NEAR(result.body.rightArm.angle, 45.0F, 0.1F);
    EXPECT_NEAR(result.body.trackedSeconds, 0.199F, 0.002F);
}

TEST_F(
    BodyTrackingDetectorTest, LooksLessOftenWhenNobodyShows
)
{
    auto const bodies = scene_.bodies;
    scene_.bodies.clear();
    step();
    step();
    EXPECT_EQ(scene_.detections, 1);

    scene_.bodies = bodies;
    EXPECT_EQ(step(100).status, BodyTrackingStatus::Valid);
    EXPECT_EQ(scene_.detections, 2);

    scene_.bodies.clear();
    step();
    step();
    EXPECT_EQ(scene_.detections, 4);
}

TEST_F(
    BodyTrackingDetectorTest, PicksTheClosestBody
)
{
    auto child = signaller::standing({540.0F, 300.0F}, 0.0F, 0.0F);
    child.image.at(body::NOSE).y = 400.0F;
    scene_.bodies.insert(scene_.bodies.begin(), child);

    EXPECT_NEAR(step().body.leftArm.angle, 90.0F, 0.1F);
}

TEST_F(
    BodyTrackingDetectorTest, KeepsTheTimeThroughAShortLoss
)
{
    step();
    step(200);
    auto const bodies = scene_.bodies;
    scene_.bodies.clear();
    EXPECT_EQ(step().status, BodyTrackingStatus::BodyUnavailable);

    scene_.bodies = bodies;
    EXPECT_NEAR(step().body.trackedSeconds, 0.266F, 0.002F);

    scene_.bodies.clear();
    step(500);
    scene_.bodies = bodies;
    EXPECT_FLOAT_EQ(step().body.trackedSeconds, 0.0F);
}

TEST_F(
    BodyTrackingDetectorTest, DropsATrackWithoutAVisibleShoulder
)
{
    step();
    auto& visibility = scene_.bodies.front().visibility;
    visibility.at(body::LEFT_SHOULDER) = 0.2F;
    EXPECT_EQ(step().status, BodyTrackingStatus::Valid);

    visibility.at(body::RIGHT_SHOULDER) = 0.2F;
    EXPECT_EQ(step().status, BodyTrackingStatus::BodyUnavailable);
    EXPECT_EQ(scene_.detections, 2);
}

TEST_F(
    BodyTrackingDetectorTest, LeavesAGhostForTheRealPlayer
)
{
    step();
    auto ghost = scene_.bodies.front();
    auto player = signaller::standing({1500.0F, 200.0F}, 0.0F, 0.0F);
    scene_.undetected = {ghost};
    scene_.bodies = {player};

    EXPECT_NEAR(step(500).body.leftArm.angle, 90.0F, 0.1F);

    auto const found = step(500).body;
    EXPECT_NEAR(found.leftArm.angle, 0.0F, 0.1F);
    EXPECT_FLOAT_EQ(found.trackedSeconds, 0.0F);
}

TEST_F(
    BodyTrackingDetectorTest, KeepsThePlayerWhenSomeoneCloserPasses
)
{
    step();
    auto passer = signaller::standing({1500.0F, 200.0F}, 0.0F, 0.0F);
    passer.next.size *= 2.0F;
    scene_.bodies.push_back(passer);

    EXPECT_NEAR(step(1100).body.leftArm.angle, 90.0F, 0.1F);
    EXPECT_EQ(scene_.detections, 2);
}

TEST_F(
    BodyTrackingDetectorTest, PrefersTheBodyOfTheFollowedFace
)
{
    step();
    auto const other = signaller::standing({540.0F, 300.0F}, 0.0F, 0.0F);
    scene_.bodies.push_back(other);
    auto const& nose = other.image.at(body::NOSE);
    follow({(nose.x - 20.0F) / 640.0F, (nose.y - 25.0F) / 480.0F, 40.0F / 640.0F, 50.0F / 480.0F});

    auto const found = step(1100).body;
    EXPECT_NEAR(found.leftArm.angle, 0.0F, 0.1F);
    EXPECT_FLOAT_EQ(found.trackedSeconds, 0.0F);

    follow({0.0F, 0.0F, 0.05F, 0.05F});
    EXPECT_NEAR(step(300).body.leftArm.angle, 0.0F, 0.1F);
}

TEST_F(
    BodyTrackingDetectorTest, KeepsAPlayerTheDetectorMisses
)
{
    step();
    scene_.undetected = scene_.bodies;
    scene_.bodies.clear();

    EXPECT_EQ(step(1100).status, BodyTrackingStatus::Valid);
}

TEST_F(
    BodyTrackingDetectorTest, IgnoresAWeakObservation
)
{
    scene_.bodies.front().presence = 0.3F;

    EXPECT_EQ(step().status, BodyTrackingStatus::BodyUnavailable);
}

TEST_F(
    BodyTrackingDetectorTest, FadesVisibilityInsteadOfFlickering
)
{
    step();
    scene_.bodies.front().visibility.at(body::LEFT_WRIST) = 0.1F;

    auto const wrist = step().body.landmarks.at(body::LEFT_WRIST);

    EXPECT_NEAR(wrist.visibility, 0.7F, 1e-3F);
}

TEST(
    BodyTrackingDetectorInputTest, NeedsModelsAndAFrame
)
{
    EXPECT_THROW(
        BodyTrackingDetector(std::unique_ptr<ufeel::internal::BodyModels>()), std::invalid_argument
    );

    Scene scene;
    BodyTrackingDetector detector(std::make_unique<FakeBodyModels>(scene));
    EXPECT_EQ(detector.process(cv::Mat()).status, BodyTrackingStatus::FrameUnavailable);
}

TEST(
    BodyModelsTest, FindsTheBodyOfTheAstronaut
)
{
    auto const frame = cv::imread(RESOURCES_DIR_PATH "/astronaut.png");
    ASSERT_FALSE(frame.empty());
    BodyTrackingDetector detector(DATA_PROCESSOR_MODEL_DIR_PATH);

    auto const result = detector.process(frame);

    ASSERT_EQ(result.status, BodyTrackingStatus::Valid);
    EXPECT_GT(result.body.presence, 0.8F);
    EXPECT_NEAR(result.body.landmarks.at(body::NOSE).x, 0.44F, 0.04F);
    EXPECT_NEAR(result.body.landmarks.at(body::NOSE).y, 0.24F, 0.04F);
    EXPECT_GT(
        result.body.landmarks.at(body::LEFT_SHOULDER).x,
        result.body.landmarks.at(body::RIGHT_SHOULDER).x
    );
    EXPECT_NEAR(result.body.lean, -8.0F, 6.0F);
}

TEST(
    BodyModelsTest, FindsNoBodyWithoutAPicture
)
{
    std::string const models = DATA_PROCESSOR_MODEL_DIR_PATH "/BodyTracking";
    ufeel::internal::BodyDetectionModel bodies(models);
    ufeel::internal::BodyLandmarkModel landmarks(models);

    EXPECT_TRUE(bodies.detect(cv::Mat()).empty());
    EXPECT_TRUE(bodies.detect(cv::Mat(480, 640, CV_8UC3, cv::Scalar::all(0))).empty());
    EXPECT_FALSE(landmarks.run(cv::Mat(), CropRegion{}));
}
