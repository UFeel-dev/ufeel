#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "Library/EyeTracking/TestSupport/SimulatedFace.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

#ifndef DATA_PROCESSOR_MODEL_DIR_PATH
#define DATA_PROCESSOR_MODEL_DIR_PATH ""
#endif // DATA_PROCESSOR_MODEL_DIR_PATH
#ifndef RESOURCES_DIR_PATH
#define RESOURCES_DIR_PATH ""
#endif // RESOURCES_DIR_PATH

namespace
{

constexpr double DEGREE = std::numbers::pi / 180.0;
constexpr auto FRAME_INTERVAL = std::chrono::milliseconds(33);
constexpr auto bothEyesClosed = EyeStateLeftClosed | EyeStateRightClosed;
auto basePosition() -> cv::Vec3d
{
    return {0.0, 60.0, 600.0};
}

auto createDetector() -> EyeTrackingDetector
{
    return EyeTrackingDetector(DATA_PROCESSOR_MODEL_DIR_PATH);
}

auto makeTestFrame(
    int value = 0
) -> cv::Mat
{
    return {
        SimulatedFace::FRAME_HEIGHT,
        SimulatedFace::FRAME_WIDTH,
        CV_8UC3,
        cv::Scalar(value % 256, (value / 256) % 256, 0)};
}

struct HeadOffset
{
    double yaw = 0.0;
    double pitch = 0.0;
    double roll = 0.0;
    cv::Vec3d position;
};

class Simulation
{
public:

    explicit Simulation(
        std::uint32_t seed = 7
    )
    {
        auto provider = std::make_unique<SimulatedFace>(seed);
        face = provider.get();
        detector = std::make_unique<EyeTrackingDetector>(std::move(provider));
        look({0.5, 0.5});
    }

    auto step(
        int frames = 1
    ) -> EyeTrackingResult
    {
        EyeTrackingResult result;
        for (int index = 0; index < frames; ++index)
        {
            now += FRAME_INTERVAL;
            result = detector->process(makeTestFrame(++frame), now);
        }
        return result;
    }

    void look(
        cv::Point2d target, const HeadOffset& offset = {}, double follow = 0.15
    ) const
    {
        face->target = target;
        face->pose.position = basePosition() + offset.position;
        face->faceScreenPoint(
            {0.5 + ((target.x - 0.5) * follow), 0.5 + ((target.y - 0.5) * follow)}
        );
        face->pose.yaw += offset.yaw;
        face->pose.pitch += offset.pitch;
        face->pose.roll += offset.roll;
    }

    auto calibrate() -> bool
    {
        const std::array<cv::Point2d, 9> targets{{
            {0.5, 0.5},
            {0.1, 0.1},
            {0.1, 0.9},
            {0.9, 0.1},
            {0.9, 0.9},
            {0.1, 0.5},
            {0.5, 0.1},
            {0.9, 0.5},
            {0.5, 0.9},
        }};
        detector->beginCalibration();
        look(targets.at(0));
        step(30);
        for (auto const target : targets)
        {
            look(target);
            if (!detector->setCalibrationTarget(
                    static_cast<float>(target.x), static_cast<float>(target.y), now
                ))
            {
                return false;
            }
            for (int poll = 0;
                 poll < 20 && detector->calibrationProgress().samplesForCurrentTarget <
                                  GAZE_MINIMUM_SAMPLES_PER_TARGET;
                 ++poll)
            {
                step(6);
            }
        }
        return detector->finishCalibration();
    }

    auto meanError(
        const HeadOffset& offset = {}
    ) -> double
    {
        double error = 0.0;
        int count = 0;
        for (double const y : {0.2, 0.5, 0.8})
        {
            for (double const x : {0.2, 0.5, 0.8})
            {
                look({x, y}, offset);
                for (int index = 0; index < 30; ++index)
                {
                    auto const result = step();
                    if (index >= 20)
                    {
                        error += result.status == EyeTrackingStatus::Valid
                                     ? std::hypot(result.x - x, result.y - y)
                                     : 1.0;
                        ++count;
                    }
                }
            }
        }
        return error / count;
    }

    std::unique_ptr<EyeTrackingDetector> detector;
    SimulatedFace* face = nullptr;
    EyeTrackingDetector::Clock::time_point now = EyeTrackingDetector::Clock::now();
    int frame = 0;
};

class TemporaryProfile
{
public:

    TemporaryProfile()
        : path(
              std::filesystem::temp_directory_path() /
              (std::string("ufeel-eye-tracking-detector-") +
               ::testing::UnitTest::GetInstance()->current_test_info()->name() + ".dat")
          )
    {
    }

    ~TemporaryProfile()
    {
        std::error_code error;
        std::filesystem::remove(path, error);
        std::filesystem::remove(path.string() + ".tmp", error);
        std::filesystem::remove(path.string() + ".bak", error);
    }

    TemporaryProfile(const TemporaryProfile&) = delete;
    auto operator=(const TemporaryProfile&) -> TemporaryProfile& = delete;
    TemporaryProfile(TemporaryProfile&&) = delete;
    auto operator=(TemporaryProfile&&) -> TemporaryProfile& = delete;

    std::filesystem::path path;
};

} // namespace

TEST(
    EyeTrackingDetectorTest, ReportsFrameAndDetectionAvailability
)
{
    auto detector = createDetector();
    const cv::Mat frame(480, 640, CV_8UC3, cv::Scalar(0, 0, 0));

    EXPECT_EQ(detector.process(cv::Mat{}).status, EyeTrackingStatus::FrameUnavailable);

    detector.toggleEyeTrackingDetection(false);
    EXPECT_EQ(detector.process(frame).status, EyeTrackingStatus::Disabled);

    detector.toggleEyeTrackingDetection(true);
    EXPECT_EQ(detector.process(frame).status, EyeTrackingStatus::FaceUnavailable);
    detector.close();
}

TEST(
    EyeTrackingDetectorTest, ProcessesAvailableFaceImage
)
{
    auto detector = createDetector();
    const auto frame =
        cv::imread(std::string(RESOURCES_DIR_PATH) + "/astronaut.png", cv::IMREAD_COLOR);
    ASSERT_FALSE(frame.empty());

    auto const result = detector.process(frame);
    EXPECT_EQ(result.status, EyeTrackingStatus::NotCalibrated);
    EXPECT_EQ(result.eyeState, EyeStateTracked);
}

TEST(
    EyeTrackingDetectorTest, ValidatesCalibrationTargetsAndReportsFailure
)
{
    auto detector = createDetector();
    const float nan = std::numeric_limits<float>::quiet_NaN();

    EXPECT_FALSE(detector.setCalibrationTarget(0.5F, 0.5F));
    EXPECT_FALSE(detector.finishCalibration());
    EXPECT_EQ(
        detector.calibrationDiagnostics().failureReason,
        EyeTrackingCalibrationFailureReason::NotCalibrating
    );

    detector.beginCalibration();
    EXPECT_FALSE(detector.setCalibrationTarget(nan, 0.5F));
    EXPECT_FALSE(detector.setCalibrationTarget(-0.1F, 0.5F));
    EXPECT_FALSE(detector.setCalibrationTarget(1.1F, 0.5F));
    EXPECT_FALSE(detector.setCalibrationTarget(0.5F, -0.1F));
    EXPECT_FALSE(detector.setCalibrationTarget(0.5F, 1.1F));
    EXPECT_TRUE(detector.setCalibrationTarget(0.5F, 0.5F));
    EXPECT_TRUE(detector.setCalibrationTarget(0.5F, 0.5F));
    EXPECT_TRUE(detector.setCalibrationTarget(0.2F, 0.8F));

    const auto progress = detector.calibrationProgress();
    EXPECT_EQ(progress.targetCount, 2U);
    EXPECT_EQ(progress.targetsWithEnoughSamples, 0U);
    EXPECT_EQ(progress.samplesForCurrentTarget, 0U);
    EXPECT_EQ(progress.requiredSamplesPerTarget, GAZE_MINIMUM_SAMPLES_PER_TARGET);

    EXPECT_FALSE(detector.finishCalibration());
    EXPECT_EQ(
        detector.calibrationDiagnostics().failureReason,
        EyeTrackingCalibrationFailureReason::InsufficientSamples
    );
    EXPECT_FALSE(detector.saveCalibrationProfile(""));
    EXPECT_FALSE(detector.loadCalibrationProfile(""));

    detector.beginCalibration();
    detector.cancelCalibration();
    EXPECT_EQ(detector.calibrationProgress().targetCount, 0U);
    EXPECT_EQ(
        detector.calibrationDiagnostics().failureReason, EyeTrackingCalibrationFailureReason::None
    );
}

TEST(
    EyeTrackingDetectorTest, EnforcesMaximumCalibrationTargetCount
)
{
    auto detector = createDetector();
    detector.beginCalibration();

    for (std::size_t index = 0; index < GAZE_MAXIMUM_CALIBRATION_TARGETS; ++index)
    {
        const auto x = static_cast<float>(index % 8) / 7.0F;
        const auto row = index / 8;
        const auto y = static_cast<float>(row) / 7.0F;
        ASSERT_TRUE(detector.setCalibrationTarget(x, y));
    }

    EXPECT_EQ(detector.calibrationProgress().targetCount, GAZE_MAXIMUM_CALIBRATION_TARGETS);
    EXPECT_FALSE(detector.setCalibrationTarget(0.37F, 0.41F));
}

TEST(
    EyeTrackingDetectorTest, ReportsCalibratingForEveryUsableFrame
)
{
    Simulation simulation;
    simulation.detector->beginCalibration();

    for (int index = 0; index <= 50; ++index)
    {
        EXPECT_EQ(simulation.step().status, EyeTrackingStatus::Calibrating);
    }
}

TEST(
    EyeTrackingDetectorTest, AcceptsEyelidsLoweredByDownwardGazeButDetectsBlinks
)
{
    Simulation simulation;
    simulation.detector->beginCalibration();
    ASSERT_EQ(simulation.step(20).status, EyeTrackingStatus::Calibrating);

    simulation.face->setEyelidOpening(0.85);
    auto result = simulation.step();
    EXPECT_EQ(result.status, EyeTrackingStatus::Calibrating);
    EXPECT_EQ(result.eyeState, EyeStateTracked);

    simulation.face->setEyelidOpening(0.1);
    result = simulation.step(3);
    EXPECT_EQ(result.status, EyeTrackingStatus::Calibrating);
    EXPECT_EQ(result.eyeState, EyeStateTracked | bothEyesClosed);
    EXPECT_GT(result.eyesClosedSeconds, 0.0F);
    EXPECT_EQ(result.blinkCount, 0U);

    simulation.face->setEyelidOpening(1.0);
    result = simulation.step();
    EXPECT_EQ(result.eyeState, EyeStateTracked);
    EXPECT_EQ(result.blinkCount, 1U);
}

TEST(
    EyeTrackingDetectorTest, ReportsGazeDirectionsWithoutCalibration
)
{
    Simulation simulation;

    auto result = simulation.step(60);
    EXPECT_EQ(result.status, EyeTrackingStatus::NotCalibrated);
    EXPECT_EQ(result.directions, EyeTrackingCenter);

    simulation.look({0.0, 0.5}, {}, 0.0);
    result = simulation.step(15);
    EXPECT_EQ(result.status, EyeTrackingStatus::NotCalibrated);
    EXPECT_EQ(result.directions, EyeTrackingLeft);
    EXPECT_LT(result.gazeX, -0.5F);

    simulation.look({1.0, 0.5}, {}, 0.0);
    result = simulation.step(15);
    EXPECT_EQ(result.directions, EyeTrackingRight);

    simulation.look({0.5, 0.5}, {}, 0.0);
    simulation.step(30);
    simulation.detector->setHeadWeight(1.0F);
    simulation.look({0.5, -0.4}, {}, 1.0);
    result = simulation.step(15);
    EXPECT_NE(result.directions & EyeTrackingUp, 0U);
}

TEST(
    EyeTrackingDetectorTest, HoldsPositionAndDirectionWhileEyesAreClosed
)
{
    Simulation simulation;
    ASSERT_TRUE(simulation.calibrate());

    simulation.look({0.2, 0.5});
    auto const open = simulation.step(20);
    ASSERT_EQ(open.status, EyeTrackingStatus::Valid);

    simulation.face->setEyelidOpening(0.1);
    simulation.face->target = {0.9, 0.9};
    auto const closed = simulation.step(3);
    EXPECT_EQ(closed.status, EyeTrackingStatus::Valid);
    EXPECT_EQ(closed.eyeState, EyeStateTracked | bothEyesClosed);
    EXPECT_FLOAT_EQ(closed.x, open.x);
    EXPECT_FLOAT_EQ(closed.y, open.y);
    EXPECT_FLOAT_EQ(closed.gazeX, open.gazeX);
    EXPECT_EQ(closed.directions, open.directions);
}

TEST(
    EyeTrackingDetectorTest, CollectsCalibrationSamplesAfterSettleTime
)
{
    Simulation simulation;
    const auto start = simulation.now;
    auto& detector = *simulation.detector;
    detector.beginCalibration();
    ASSERT_TRUE(detector.setCalibrationTarget(0.5F, 0.5F, start));

    EXPECT_EQ(
        detector.process(makeTestFrame(1), start + std::chrono::milliseconds(999)).status,
        EyeTrackingStatus::Calibrating
    );
    EXPECT_EQ(detector.calibrationProgress().samplesForCurrentTarget, 0U);

    for (std::size_t sample = 0; sample <= GAZE_MAXIMUM_SAMPLES_PER_TARGET; ++sample)
    {
        static_cast<void>(detector.process(
            makeTestFrame(static_cast<int>(sample) + 2),
            start + std::chrono::seconds(1) + (FRAME_INTERVAL * static_cast<int>(sample))
        ));
    }
    EXPECT_EQ(
        detector.calibrationProgress().samplesForCurrentTarget, GAZE_MAXIMUM_SAMPLES_PER_TARGET
    );

    auto const later = start + std::chrono::seconds(30);
    ASSERT_TRUE(detector.setCalibrationTarget(0.2F, 0.2F, later));
    static_cast<void>(detector.process(makeTestFrame(1), later));
    EXPECT_EQ(detector.calibrationProgress().samplesForCurrentTarget, 0U);
}

TEST(
    EyeTrackingDetectorTest, ReportsFeatureQualityFailures
)
{
    Simulation simulation;
    auto& face = *simulation.face;

    face.faceVisible = false;
    EXPECT_EQ(simulation.step().status, EyeTrackingStatus::FaceUnavailable);
    face.faceVisible = true;

    face.leftIrisCount = 4;
    EXPECT_EQ(simulation.step().status, EyeTrackingStatus::LowQuality);
    face.leftIrisCount = 5;
    face.leftEyeAvailable = false;
    EXPECT_EQ(simulation.step().status, EyeTrackingStatus::LowQuality);
    face.leftEyeAvailable = true;

    face.leftEyelidOpening = 0.1;
    simulation.step(5);
    face.leftEyelidOpening = 0.1;
    auto const wink = simulation.step();
    EXPECT_EQ(wink.status, EyeTrackingStatus::NotCalibrated);
    EXPECT_EQ(wink.eyeState, EyeStateTracked | EyeStateLeftClosed);
    face.leftEyelidOpening = 1.0;

    face.setEyelidOpening(3.0);
    EXPECT_EQ(simulation.step().status, EyeTrackingStatus::LowQuality);
    face.setEyelidOpening(1.0);
    EXPECT_EQ(simulation.step().status, EyeTrackingStatus::NotCalibrated);

    auto const infinity = std::numeric_limits<float>::infinity();
    for (int const landmark : {33, 151, 234})
    {
        face.overrides = {{landmark, {infinity, 0.0F, 0.0F}}};
        EXPECT_EQ(simulation.step().status, EyeTrackingStatus::LowQuality) << landmark;
    }
    face.overrides = {{263, face.getFaceLandmark3DAt(362)}};
    EXPECT_EQ(simulation.step().status, EyeTrackingStatus::LowQuality);
    face.overrides.clear();
    EXPECT_EQ(simulation.step().status, EyeTrackingStatus::NotCalibrated);
}

TEST(
    EyeTrackingDetectorTest, RejectsNullLandmarkProvider
)
{
    EXPECT_THROW(
        EyeTrackingDetector(std::unique_ptr<ufeel::internal::EyeTrackingLandmarkProvider>{}),
        std::invalid_argument
    );
}

TEST(
    EyeTrackingDetectorTest, AppliesSavedCalibrationAndReportsGazeDirections
)
{
    const TemporaryProfile profile;
    {
        Simulation calibration;
        ASSERT_TRUE(calibration.calibrate());
        EXPECT_LT(calibration.detector->calibrationDiagnostics().meanCrossValidationError, 0.1);
        ASSERT_TRUE(calibration.detector->saveCalibrationProfile(profile.path.string()));
    }

    Simulation simulation(11);
    simulation.detector->beginCalibration();
    ASSERT_TRUE(simulation.detector->setCalibrationTarget(0.5F, 0.5F));
    ASSERT_TRUE(simulation.detector->loadCalibrationProfile(profile.path.string()));
    EXPECT_EQ(simulation.detector->calibrationProgress().targetCount, 0U);

    auto const centered = simulation.step(60);
    EXPECT_EQ(centered.status, EyeTrackingStatus::Valid);
    EXPECT_EQ(centered.directions, EyeTrackingCenter);
    EXPECT_NEAR(centered.x, 0.5F, 0.08F);
    EXPECT_NEAR(centered.y, 0.5F, 0.08F);
    EXPECT_GT(centered.confidence, 0.5F);

    simulation.look({0.05, 0.95});
    auto const leftDown = simulation.step(30);
    EXPECT_EQ(leftDown.status, EyeTrackingStatus::Valid);
    EXPECT_EQ(leftDown.directions, EyeTrackingLeft | EyeTrackingDown);
    EXPECT_NEAR(leftDown.x, 0.05F, 0.12F);
    EXPECT_NEAR(leftDown.y, 0.95F, 0.12F);

    const auto cached =
        simulation.detector->process(makeTestFrame(simulation.frame), simulation.now);
    EXPECT_FLOAT_EQ(cached.x, leftDown.x);
    EXPECT_FLOAT_EQ(cached.y, leftDown.y);

    simulation.look({0.95, 0.05});
    auto const rightUp = simulation.step(30);
    EXPECT_EQ(rightUp.status, EyeTrackingStatus::Valid);
    EXPECT_EQ(rightUp.directions, EyeTrackingRight | EyeTrackingUp);

    simulation.detector->clearCalibration();
    EXPECT_EQ(simulation.step(30).status, EyeTrackingStatus::NotCalibrated);
    EXPECT_FALSE(simulation.detector->saveCalibrationProfile(profile.path.string()));
}

TEST(
    EyeTrackingDetectorTest, CompensatesHeadMovementAfterCalibration
)
{
    Simulation simulation;
    ASSERT_TRUE(simulation.calibrate());

    EXPECT_LT(simulation.meanError(), 0.08);
    for (auto const& offset : {
             HeadOffset{.yaw = 15.0 * DEGREE},
             HeadOffset{.yaw = -15.0 * DEGREE},
             HeadOffset{.pitch = 10.0 * DEGREE},
             HeadOffset{.pitch = -10.0 * DEGREE},
             HeadOffset{.roll = 10.0 * DEGREE},
             HeadOffset{.position = {80.0, 0.0, 0.0}},
             HeadOffset{.position = {0.0, 50.0, 0.0}},
             HeadOffset{.position = {0.0, 0.0, -150.0}},
             HeadOffset{.position = {0.0, 0.0, 150.0}},
         })
    {
        EXPECT_LT(simulation.meanError(offset), 0.14)
            << offset.yaw << ' ' << offset.pitch << ' ' << offset.roll << ' ' << offset.position(0)
            << ' ' << offset.position(1) << ' ' << offset.position(2);
    }
}

TEST(
    EyeTrackingDetectorTest, KeepsTheUncalibratedGazeWhileTheHeadTurnsOrTheLookIsHeld
)
{
    Simulation simulation;
    simulation.step(600);

    simulation.look({0.5, 0.5}, {.yaw = 10.0 * DEGREE});
    auto const turned = simulation.step(30);
    EXPECT_NEAR(turned.gazeX, 0.0F, 0.4F);
    EXPECT_EQ(turned.directions, EyeTrackingCenter);

    simulation.look({0.75, 0.5});
    EXPECT_GT(simulation.step(750).gazeX, 0.85F);
}

TEST(
    EyeTrackingDetectorTest, LearnsANewPlayerAfterAnAbsence
)
{
    Simulation simulation;
    simulation.face->kappaY = 0.15;
    simulation.step(300);
    simulation.face->faceVisible = false;
    simulation.step(90);

    simulation.face->faceVisible = true;
    simulation.face->kappaY = -0.05;
    EXPECT_NEAR(simulation.step(60).gazeY, 0.0F, 0.3F);
}

TEST(
    EyeTrackingDetectorTest, CorrectsDriftTowardConfirmedTargets
)
{
    Simulation simulation;
    EXPECT_FALSE(simulation.detector->correctDrift(0.5F, 0.5F, simulation.now));
    ASSERT_TRUE(simulation.calibrate());
    EXPECT_FALSE(simulation.detector->correctDrift(0.5F, 0.5F, simulation.now));

    simulation.face->kappaX += 4.0 * DEGREE;
    simulation.face->kappaY -= 3.0 * DEGREE;
    double const drifted = simulation.meanError();
    EXPECT_GT(drifted, 0.06);

    for (auto const target : {cv::Point2d{0.3, 0.3}, cv::Point2d{0.7, 0.7}, cv::Point2d{0.3, 0.7}})
    {
        simulation.look(target);
        simulation.step(20);
        EXPECT_FALSE(simulation.detector->correctDrift(1.5F, 0.5F, simulation.now));
        EXPECT_TRUE(simulation.detector->correctDrift(
            static_cast<float>(target.x), static_cast<float>(target.y), simulation.now
        ));
    }
    EXPECT_LT(simulation.meanError(), drifted * 0.5);

    EXPECT_FALSE(
        simulation.detector->correctDrift(0.5F, 0.5F, simulation.now + std::chrono::seconds(5))
    );

    simulation.detector->resetDriftCorrection();
    EXPECT_NEAR(simulation.meanError(), drifted, 0.02);
}

TEST(
    EyeTrackingDetectorTest, PreviewsDoNotRecordCalibrationSamplesOrKeepTracking
)
{
    Simulation simulation;
    auto& detector = *simulation.detector;
    const auto start = simulation.now;
    detector.beginCalibration();
    ASSERT_TRUE(detector.setCalibrationTarget(0.5F, 0.5F, start));

    int const resets = simulation.face->trackingResets;
    EXPECT_EQ(
        detector.preview(makeTestFrame(1), start + std::chrono::seconds(1)).status,
        EyeTrackingStatus::Calibrating
    );
    EXPECT_EQ(detector.calibrationProgress().samplesForCurrentTarget, 0U);
    EXPECT_EQ(simulation.face->trackingResets, resets + 2);

    static_cast<void>(detector.process(makeTestFrame(2), start + std::chrono::seconds(1)));
    EXPECT_EQ(detector.calibrationProgress().samplesForCurrentTarget, 1U);
}

TEST(
    EyeTrackingDetectorTest, ReadsTheSameFrameAgainAfterACalibrationChange
)
{
    Simulation simulation;
    ASSERT_TRUE(simulation.calibrate());
    ASSERT_EQ(simulation.step(30).status, EyeTrackingStatus::Valid);
    auto const sameFrame = [&simulation] -> EyeTrackingStatus {
        return simulation.detector->process(makeTestFrame(simulation.frame), simulation.now).status;
    };
    ASSERT_EQ(sameFrame(), EyeTrackingStatus::Valid);

    simulation.detector->beginCalibration();
    EXPECT_EQ(sameFrame(), EyeTrackingStatus::Calibrating);

    simulation.detector->cancelCalibration();
    ASSERT_EQ(simulation.step(30).status, EyeTrackingStatus::Valid);
    simulation.detector->clearCalibration();
    EXPECT_EQ(sameFrame(), EyeTrackingStatus::NotCalibrated);
}

TEST(
    EyeTrackingDetectorTest, AppliesADriftCorrectionToTheSameFrame
)
{
    Simulation simulation;
    ASSERT_TRUE(simulation.calibrate());
    simulation.look({0.5, 0.5});
    auto const before = simulation.step(60);
    ASSERT_EQ(before.status, EyeTrackingStatus::Valid);

    ASSERT_TRUE(simulation.detector->correctDrift(0.6F, 0.5F, simulation.now));
    auto const after =
        simulation.detector->process(makeTestFrame(simulation.frame), simulation.now);

    EXPECT_NE(after.x, before.x);
}
