#include "BodyTracking/BodyDetectionModel.hpp"
#include "BodyTracking/BodyLandmarkModel.hpp"
#include "BodyTracking/BodyPose.hpp"
#include "BodyTracking/BodyTrackingDetector.hpp"
#include "BodyTracking/BodyTrackingResult.hpp"
#include "Inference/CropRegion.hpp"
#include "Library/TestSupport/ModelFolder.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"

#include <gtest/gtest.h>
#include <stdexcept>
#include <string>

#ifndef DATA_PROCESSOR_MODEL_DIR_PATH
#define DATA_PROCESSOR_MODEL_DIR_PATH ""
#endif
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif

using ufeel::internal::CropRegion;
namespace body = ufeel::internal::body;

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

TEST(
    BodyModelsTest, FollowTheBodyFromItsDetection
)
{
    std::string const models = DATA_PROCESSOR_MODEL_DIR_PATH "/BodyTracking";
    ufeel::internal::BodyDetectionModel bodies(models);
    ufeel::internal::BodyLandmarkModel landmarks(models);
    auto const frame = cv::imread(RESOURCES_DIR_PATH "/astronaut.png");
    CropRegion const wholeFrame{
        .center = {static_cast<float>(frame.cols) / 2.0F, static_cast<float>(frame.rows) / 2.0F},
        .size = static_cast<float>(frame.rows) * 1.5F,
        .angle = 0.0F,
    };

    EXPECT_EQ(bodies.detect(frame).size(), 1U);
    auto const observation = landmarks.run(frame, wholeFrame).value();

    EXPECT_GT(observation.presence, 0.5F);
    EXPECT_FALSE(observation.next.empty());
    EXPECT_FALSE(landmarks.run(frame, CropRegion{}));
}

TEST(
    BodyModelsTest, RejectAnotherModelInPlaceOfTheirs
)
{
    ModelFolder const detector(DATA_PROCESSOR_MODEL_DIR_PATH "/BodyTracking");
    detector.replace("pose_detector.tflite", "pose_landmarks_full.tflite");
    ModelFolder const landmarks(DATA_PROCESSOR_MODEL_DIR_PATH "/BodyTracking");
    landmarks.replace("pose_landmarks_full.tflite", "pose_detector.tflite");

    EXPECT_THROW(
        const ufeel::internal::BodyDetectionModel model(detector.path()), std::runtime_error
    );
    EXPECT_THROW(
        const ufeel::internal::BodyLandmarkModel model(landmarks.path()), std::runtime_error
    );
}
