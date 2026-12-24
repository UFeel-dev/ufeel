#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandGestureModel.hpp"
#include "HandTracking/HandLandmarkModel.hpp"
#include "HandTracking/HandRegion.hpp"
#include "HandTracking/HandTrackingDetector.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Library/HandTracking/HandPose.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"

#include <chrono>
#include <cstddef>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

using hand_pose::Pose;
using ufeel::internal::CropRegion;
using ufeel::internal::HandGestureScores;
using ufeel::internal::HandObservation;
using ufeel::internal::PalmDetection;

namespace
{

constexpr float PALM = 80.0F;

struct Scene
{
    std::vector<HandObservation> hands;
    HandGestureScores gestures{};
    int detections = 0;
    int landmarkRuns = 0;
    int weakRuns = 0;
    int duplicatePalms = 1;
};

class FakeHandModels final : public ufeel::internal::HandModels
{
public:

    explicit FakeHandModels(
        Scene& scene
    )
        : scene_(scene)
    {
    }

    auto detectPalms(
        const cv::Mat& /*frame*/
    ) -> std::vector<PalmDetection> override
    {
        ++scene_.detections;
        std::vector<PalmDetection> palms;
        for (auto const& hand : scene_.hands)
        {
            auto const center = ufeel::internal::palmCenter(hand.image);
            PalmDetection palm;
            palm.score = 0.9F;
            palm.box = {center.x - (PALM / 2.0F), center.y - (PALM / 2.0F), PALM, PALM};
            auto const& wrist = hand.image.at(ufeel::internal::landmark::WRIST);
            auto const& middle = hand.image.at(ufeel::internal::landmark::MIDDLE_BASE);
            palm.keypoints.at(0) = {wrist.x, wrist.y};
            palm.keypoints.at(2) = {middle.x, middle.y};
            palms.insert(palms.end(), static_cast<std::size_t>(scene_.duplicatePalms), palm);
        }
        return palms;
    }

    auto landmarks(
        const cv::Mat& /*frame*/, const CropRegion& region
    ) -> std::optional<HandObservation> override
    {
        ++scene_.landmarkRuns;
        auto const box = region.boundingRect();
        std::optional<HandObservation> found;
        float closest = std::numeric_limits<float>::max();
        for (auto const& hand : scene_.hands)
        {
            auto const center = ufeel::internal::palmCenter(hand.image);
            float const distance = static_cast<float>(cv::norm(center - region.center));
            if (box.contains(center) && distance < closest)
            {
                closest = distance;
                found = hand;
            }
        }
        if (found && scene_.weakRuns > 0)
        {
            --scene_.weakRuns;
            found->presence = 0.3F;
        }
        return found;
    }

    auto gestures(
        const HandObservation& /*hand*/, cv::Size /*frameSize*/
    ) -> HandGestureScores override
    {
        return scene_.gestures;
    }

private:

    Scene& scene_;
};

class HandTrackingDetectorTest : public ::testing::Test
{
protected:

    [[nodiscard]] auto process(
        std::chrono::milliseconds after = std::chrono::milliseconds(33)
    ) -> HandTrackingResult
    {
        now_ += after;
        return detector_.process(frame_, now_);
    }

    static auto hand(
        cv::Point2f wrist, float rightHandScore = 0.9F
    ) -> HandObservation
    {
        return hand_pose::observation(Pose::Open, wrist, PALM, rightHandScore);
    }

    Scene scene_;
    HandTrackingDetector detector_{std::make_unique<FakeHandModels>(scene_)};
    cv::Mat frame_ = cv::Mat::zeros(480, 640, CV_8UC3);
    HandTrackingDetector::Clock::time_point now_;
};

} // namespace

TEST_F(
    HandTrackingDetectorTest, NeedsAFrameAndModels
)
{
    EXPECT_EQ(detector_.process(cv::Mat(), now_).status, HandTrackingStatus::FrameUnavailable);
    EXPECT_THROW(
        static_cast<void>(HandTrackingDetector(std::unique_ptr<ufeel::internal::HandModels>{})),
        std::invalid_argument
    );
}

TEST_F(
    HandTrackingDetectorTest, LooksForHandsLessOftenWhenNoneShows
)
{
    EXPECT_EQ(process().status, HandTrackingStatus::HandUnavailable);
    EXPECT_EQ(process().status, HandTrackingStatus::HandUnavailable);
    EXPECT_EQ(scene_.detections, 1);

    scene_.hands = {hand({320.0F, 400.0F})};
    EXPECT_EQ(process(std::chrono::milliseconds(100)).status, HandTrackingStatus::Valid);
    EXPECT_EQ(scene_.detections, 2);
}

TEST_F(
    HandTrackingDetectorTest, LooksForALostHandEveryFrameForAWhile
)
{
    ASSERT_TRUE(detector_.setMaxHands(1));
    scene_.hands = {hand({320.0F, 400.0F})};
    static_cast<void>(process());
    scene_.hands.clear();

    static_cast<void>(process(std::chrono::milliseconds(1000)));
    static_cast<void>(process());
    static_cast<void>(process());
    EXPECT_EQ(scene_.detections, 4);

    static_cast<void>(process(std::chrono::milliseconds(3000)));
    static_cast<void>(process());
    EXPECT_EQ(scene_.detections, 5);
}

TEST_F(
    HandTrackingDetectorTest, DescribesAHandOnTheFrameScale
)
{
    scene_.hands = {hand({320.0F, 400.0F})};

    auto const result = process();

    ASSERT_EQ(result.status, HandTrackingStatus::Valid);
    ASSERT_EQ(result.hands.size(), 1U);
    auto const& found = result.hands.front();
    EXPECT_EQ(found.id, 1);
    EXPECT_EQ(found.handedness, Handedness::Right);
    EXPECT_NEAR(found.handednessScore, 0.9F, 1e-5F);
    EXPECT_FLOAT_EQ(found.presence, 1.0F);
    EXPECT_FLOAT_EQ(found.landmarks.front().x, 0.5F);
    EXPECT_FLOAT_EQ(found.landmarks.front().y, 400.0F / 480.0F);
    EXPECT_NEAR(found.box.height, 2.0F * PALM / 480.0F, 1e-5F);
    EXPECT_NEAR(found.box.y + found.box.height, 400.0F / 480.0F, 1e-5F);
    EXPECT_NEAR(found.worldLandmarks.at(12).y, -1.5F * hand_pose::WORLD_PALM_METRES, 1e-5F);
    EXPECT_EQ(found.extendedFingers, 31U);
}

TEST_F(
    HandTrackingDetectorTest, FollowsATrackedHandWithoutDetecting
)
{
    ASSERT_TRUE(detector_.setMaxHands(1));
    scene_.hands = {hand({320.0F, 400.0F})};
    static_cast<void>(process());

    for (int frame = 0; frame < 10; ++frame)
    {
        scene_.hands = {hand({320.0F - (5.0F * static_cast<float>(frame)), 400.0F})};
        auto const result = process();
        ASSERT_EQ(result.hands.size(), 1U);
        EXPECT_EQ(result.hands.front().id, 1);
    }
    EXPECT_EQ(scene_.detections, 1);
    EXPECT_GT(process().hands.front().trackedSeconds, 0.3F);
}

TEST_F(
    HandTrackingDetectorTest, LooksForASecondHandNowAndThen
)
{
    scene_.hands = {hand({200.0F, 400.0F})};
    static_cast<void>(process());
    static_cast<void>(process());
    EXPECT_EQ(scene_.detections, 1);

    scene_.hands.push_back(hand({480.0F, 400.0F}, 0.1F));
    auto const result = process(std::chrono::milliseconds(100));

    ASSERT_EQ(result.hands.size(), 2U);
    EXPECT_EQ(result.hands.at(0).id, 1);
    EXPECT_EQ(result.hands.at(1).id, 2);
    EXPECT_EQ(result.hands.at(1).handedness, Handedness::Left);
    EXPECT_EQ(scene_.detections, 2);

    static_cast<void>(process(std::chrono::milliseconds(200)));
    EXPECT_EQ(scene_.detections, 2);

    ASSERT_TRUE(detector_.setMaxHands(1));
    EXPECT_EQ(process().hands.size(), 1U);
}

TEST_F(
    HandTrackingDetectorTest, KeepsOneHandFromOverlappingPalms
)
{
    scene_.duplicatePalms = 3;
    scene_.hands = {hand({320.0F, 400.0F})};

    EXPECT_EQ(process().hands.size(), 1U);
    EXPECT_EQ(process(std::chrono::milliseconds(200)).hands.size(), 1U);
}

TEST_F(
    HandTrackingDetectorTest, KeepsTheIdOfAHandBackSoon
)
{
    scene_.hands = {hand({320.0F, 400.0F})};
    static_cast<void>(process());

    scene_.hands.clear();
    EXPECT_EQ(process().status, HandTrackingStatus::HandUnavailable);
    scene_.hands = {hand({330.0F, 400.0F})};
    EXPECT_EQ(process(std::chrono::milliseconds(200)).hands.front().id, 1);

    scene_.hands.clear();
    static_cast<void>(process());
    static_cast<void>(process(std::chrono::milliseconds(500)));
    scene_.hands = {hand({330.0F, 400.0F})};
    EXPECT_EQ(process().hands.front().id, 2);
}

TEST_F(
    HandTrackingDetectorTest, FollowsAFastHandThroughMotionBlur
)
{
    scene_.hands = {hand({500.0F, 400.0F})};
    static_cast<void>(process());

    scene_.hands.clear();
    static_cast<void>(process(std::chrono::milliseconds(66)));
    static_cast<void>(process(std::chrono::milliseconds(66)));
    scene_.hands = {hand({150.0F, 400.0F})};
    auto const result = process(std::chrono::milliseconds(66));

    ASSERT_EQ(result.hands.size(), 1U);
    EXPECT_EQ(result.hands.front().id, 1);
    EXPECT_EQ(result.hands.front().lastSwipe, HandSwipe::Right);
}

TEST_F(
    HandTrackingDetectorTest, KeepsTheClosestLostHand
)
{
    scene_.hands = {hand({150.0F, 400.0F}), hand({500.0F, 400.0F})};
    static_cast<void>(process());

    scene_.hands.clear();
    static_cast<void>(process());
    scene_.hands = {hand({470.0F, 400.0F})};
    auto const result = process(std::chrono::milliseconds(100));

    ASSERT_EQ(result.hands.size(), 1U);
    EXPECT_EQ(result.hands.front().id, 2);
}

TEST_F(
    HandTrackingDetectorTest, RetriesAWeakFirstLook
)
{
    scene_.hands = {hand({320.0F, 400.0F})};
    scene_.weakRuns = 1;
    EXPECT_EQ(process().hands.size(), 1U);
}

TEST_F(
    HandTrackingDetectorTest, DropsAHandSeenWeakly
)
{
    scene_.hands = {hand({320.0F, 400.0F})};
    scene_.weakRuns = 2;
    EXPECT_EQ(process().status, HandTrackingStatus::HandUnavailable);

    static_cast<void>(process());
    scene_.weakRuns = 3;
    EXPECT_EQ(process().status, HandTrackingStatus::HandUnavailable);
}

TEST_F(
    HandTrackingDetectorTest, SettlesHandednessOverTime
)
{
    scene_.hands = {hand({320.0F, 400.0F}, 0.8F)};
    static_cast<void>(process());
    scene_.hands = {hand({320.0F, 400.0F}, 0.3F)};

    auto const result = process();

    EXPECT_EQ(result.hands.front().handedness, Handedness::Right);
    EXPECT_NEAR(result.hands.front().handednessScore, 0.55F, 1e-5F);
}

TEST_F(
    HandTrackingDetectorTest, ReportsTheHeldGesture
)
{
    scene_.hands = {hand({320.0F, 400.0F})};
    scene_.gestures.at(static_cast<std::size_t>(HandGesture::Victory)) = 0.8F;

    for (int frame = 0; frame < 6; ++frame)
    {
        static_cast<void>(process());
    }

    EXPECT_EQ(process().hands.front().gesture, HandGesture::Victory);
}

TEST_F(
    HandTrackingDetectorTest, ValidatesItsSettings
)
{
    EXPECT_EQ(detector_.maxHands(), 2);
    EXPECT_FALSE(detector_.setMaxHands(0));
    EXPECT_FALSE(detector_.setMaxHands(3));
    EXPECT_TRUE(detector_.setMaxHands(1));
    EXPECT_EQ(detector_.maxHands(), 1);

    EXPECT_FALSE(detector_.setPointerArea({.x = 0.5F, .y = 0.0F, .width = 0.6F, .height = 1.0F}));
    EXPECT_FALSE(detector_.setPointerArea({.x = 0.0F, .y = 0.0F, .width = 0.0F, .height = 1.0F}));
    EXPECT_FALSE(detector_.setPointerArea(
        {.x = std::numeric_limits<float>::quiet_NaN(), .y = 0.0F, .width = 0.5F, .height = 0.5F}
    ));
    EXPECT_TRUE(detector_.setPointerArea({.x = 0.0F, .y = 0.0F, .width = 1.0F, .height = 1.0F}));
    EXPECT_FLOAT_EQ(detector_.pointerArea().width, 1.0F);
}

TEST_F(
    HandTrackingDetectorTest, StartsOverAfterAPause
)
{
    scene_.hands = {hand({160.0F, 400.0F}, 1.0F)};
    for (int i = 0; i < 30; ++i)
    {
        ASSERT_EQ(process().hands.front().id, 1);
    }

    scene_.hands = {hand({500.0F, 300.0F}, 0.0F)};
    auto const result = process(std::chrono::minutes(10));

    ASSERT_EQ(result.hands.size(), 1U);
    EXPECT_NE(result.hands.front().id, 1);
    EXPECT_EQ(result.hands.front().handedness, Handedness::Left);
    EXPECT_LT(result.hands.front().trackedSeconds, 1.0F);
}
