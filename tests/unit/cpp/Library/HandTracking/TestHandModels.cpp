#include "HandTracking/HandFingers.hpp"
#include "HandTracking/HandGestureModel.hpp"
#include "HandTracking/HandLandmarkModel.hpp"
#include "HandTracking/HandRegion.hpp"
#include "HandTracking/HandTrackingDetector.hpp"
#include "HandTracking/HandTrackingResult.hpp"
#include "HandTracking/PalmDetectionModel.hpp"
#include "Inference/CropRegion.hpp"
#include "Library/HandTracking/HandPose.hpp"
#include "Library/TestSupport/ModelFolder.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/imgcodecs.hpp"

#include <algorithm>
#include <chrono>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

#ifndef DATA_PROCESSOR_MODEL_DIR_PATH
#define DATA_PROCESSOR_MODEL_DIR_PATH ""
#endif
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif

namespace
{

constexpr const char* MODELS = DATA_PROCESSOR_MODEL_DIR_PATH "/HandTracking";

auto fixture() -> cv::Mat
{
    return cv::imread(RESOURCES_DIR_PATH "/hand.jpg");
}

auto bestGesture(
    const ufeel::internal::HandGestureScores& scores
) -> HandGesture
{
    return static_cast<HandGesture>(std::ranges::max_element(scores) - scores.begin());
}

} // namespace

TEST(
    HandModelsTest, FindsTheLandmarksOfTheFixtureHand
)
{
    auto const frame = fixture();
    ASSERT_FALSE(frame.empty());
    ufeel::internal::PalmDetectionModel palms(MODELS);
    ufeel::internal::HandLandmarkModel landmarks(MODELS);
    auto const detected = palms.detect(frame);
    ASSERT_EQ(detected.size(), 1U);

    auto const observation =
        landmarks.run(frame, ufeel::internal::regionFromPalm(detected.front())).value();

    EXPECT_GT(observation.presence, 0.9F);
    EXPECT_LT(observation.rightHandScore, 0.1F);
    EXPECT_NEAR(observation.image.at(0).x, 292.0F, 12.0F);
    EXPECT_NEAR(observation.image.at(0).y, 367.0F, 12.0F);
    EXPECT_NEAR(observation.image.at(8).x, 341.0F, 12.0F);
    EXPECT_NEAR(observation.image.at(8).y, 132.0F, 12.0F);
    EXPECT_NEAR(ufeel::internal::palmLength(observation.world), 0.09F, 0.03F);
    EXPECT_FALSE(landmarks.run(cv::Mat(), ufeel::internal::regionFromPalm(detected.front())));
    EXPECT_FALSE(landmarks.run(frame, ufeel::internal::CropRegion{}));
}

TEST(
    HandModelsTest, ClassifiesGestures
)
{
    auto const frame = fixture();
    ufeel::internal::PalmDetectionModel palms(MODELS);
    ufeel::internal::HandLandmarkModel landmarks(MODELS);
    ufeel::internal::HandGestureModel gestures(MODELS);
    auto const observation =
        landmarks.run(frame, ufeel::internal::regionFromPalm(palms.detect(frame).front())).value();

    auto const scores =
        gestures.classify(ufeel::internal::gestureFeatures(observation, frame.size()));

    EXPECT_EQ(bestGesture(scores), HandGesture::OpenPalm);
    float total = 0.0F;
    for (auto const score : scores)
    {
        total += score;
    }
    EXPECT_NEAR(total, 1.0F, 1e-3F);
}

TEST(
    HandModelsTest, NormalizesGestureFeaturesLikeMediaPipe
)
{
    auto const hand = hand_pose::observation(hand_pose::Pose::Open, {320.0F, 400.0F}, 100.0F, 0.2F);

    auto const features = ufeel::internal::gestureFeatures(hand, {640, 480});

    EXPECT_FLOAT_EQ(features.landmarks.at(0), 0.0F);
    EXPECT_FLOAT_EQ(features.landmarks.at(1), 0.0F);
    EXPECT_NEAR(features.landmarks.at((12 * 3) + 1), -2.0F / 2.0F, 1e-4F);
    EXPECT_FLOAT_EQ(features.handedness, 0.8F);
    EXPECT_NEAR(features.worldLandmarks.at((12 * 3) + 1), -2.0F / 2.0F, 1e-4F);
    EXPECT_FLOAT_EQ(ufeel::internal::gestureFeatures(hand, {}).handedness, 0.0F);
}

TEST(
    HandModelsTest, NeedTheirFiles
)
{
    EXPECT_ANY_THROW(ufeel::internal::HandLandmarkModel("/missing"));
    EXPECT_ANY_THROW(ufeel::internal::HandGestureModel("/missing"));
    EXPECT_ANY_THROW(HandTrackingDetector("/missing"));
}

TEST(
    HandModelsTest, RejectAnotherModelInPlaceOfTheirs
)
{
    const ModelFolder folder(MODELS);
    folder.replace("palm_detection_full.tflite", "gesture_embedder.tflite");
    folder.replace("hand_landmark_full.tflite", "gesture_embedder.tflite");
    folder.replace("canned_gesture_classifier.tflite", "gesture_embedder.tflite");

    EXPECT_THROW(
        const ufeel::internal::PalmDetectionModel model(folder.path()), std::runtime_error
    );
    EXPECT_THROW(const ufeel::internal::HandLandmarkModel model(folder.path()), std::runtime_error);
    EXPECT_THROW(const ufeel::internal::HandGestureModel model(folder.path()), std::runtime_error);
}

TEST(
    HandModelsTest, FindNoPalmInAnEmptyFrame
)
{
    ufeel::internal::PalmDetectionModel palms(MODELS);

    EXPECT_TRUE(palms.detect(cv::Mat()).empty());
}

TEST(
    HandModelsTest, TracksTheFixtureHandEndToEnd
)
{
    auto const frame = fixture();
    HandTrackingDetector detector(DATA_PROCESSOR_MODEL_DIR_PATH);
    auto now = HandTrackingDetector::Clock::now();
    HandTrackingResult result;
    for (int count = 0; count < 6; ++count)
    {
        now += std::chrono::milliseconds(33);
        result = detector.process(frame, now);
    }

    ASSERT_EQ(result.status, HandTrackingStatus::Valid);
    ASSERT_EQ(result.hands.size(), 1U);
    auto const& hand = result.hands.front();
    EXPECT_EQ(hand.handedness, Handedness::Left);
    EXPECT_GT(hand.handednessScore, 0.9F);
    EXPECT_NEAR(hand.landmarks.at(0).x, 0.456F, 0.015F);
    EXPECT_NEAR(hand.landmarks.at(0).y, 0.864F, 0.02F);
    EXPECT_NEAR(hand.landmarks.at(8).x, 0.533F, 0.015F);
    EXPECT_NEAR(hand.landmarks.at(8).y, 0.311F, 0.02F);
    EXPECT_EQ(hand.gesture, HandGesture::OpenPalm);
    EXPECT_EQ(hand.extendedFingers & HandFingerIndex, HandFingerIndex);
    EXPECT_FALSE(hand.pinching);

    auto const empty = detector.process(
        cv::imread(RESOURCES_DIR_PATH "/astronaut.png"), now + std::chrono::seconds(1)
    );
    EXPECT_EQ(empty.status, HandTrackingStatus::HandUnavailable);
}
