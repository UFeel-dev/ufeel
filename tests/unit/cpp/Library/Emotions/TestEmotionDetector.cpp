#include "Emotions/EmotionCalibrationModel.hpp"
#include "Emotions/EmotionDetector.hpp"
#include "Emotions/EmotionResult.hpp"
#include "Library/Emotions/EmotionTestPaths.hpp"
#include "Library/TestSupport/Fixtures.hpp"
#include "nlohmann/json.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/imgproc.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <system_error>

TEST(
    EmotionDetectorTest, DetectsHappinessOnFaceFixture
)
{
    EmotionDetector detector(emotionModelDirectory());
    const auto face = loadFaceFrame();
    ASSERT_FALSE(face.empty());

    const auto firstResult = detector.process(face);
    const auto cachedResult = detector.process(face);

    EXPECT_EQ(cachedResult, firstResult);
    EXPECT_EQ(firstResult.status, EmotionStatus::Valid);
    ASSERT_TRUE(firstResult.emotions.contains("happy"));
    for (const auto& [label, score] : firstResult.emotions)
    {
        EXPECT_NE(std::ranges::find(detector.classes(), label), detector.classes().end());
        EXPECT_TRUE(std::isfinite(score));
        EXPECT_GE(score, 0.0F);
        EXPECT_LE(score, 1.0F);
    }
}

TEST(
    EmotionDetectorTest, AcceptsGreyscaleAndBgraFrames
)
{
    EmotionDetector detector(emotionModelDirectory());
    cv::Mat bgra;
    cv::cvtColor(loadFaceFrame(), bgra, cv::COLOR_BGR2BGRA);

    EXPECT_TRUE(detector.process(makeGreyscaleFaceFrame()).emotions.contains("happy"));
    EXPECT_TRUE(detector.process(bgra).emotions.contains("happy"));
}

TEST(
    EmotionDetectorTest, ReturnsNoEmotionWithoutAFace
)
{
    EmotionDetector detector(emotionModelDirectory());

    for (const auto& frame : {makeBlankFrame(), makeSmallFaceFrame()})
    {
        const auto result = detector.process(frame);
        EXPECT_EQ(result.status, EmotionStatus::FaceUnavailable);
        EXPECT_FALSE(result.facePresent());
        EXPECT_TRUE(result.emotions.empty());
    }
}

TEST(
    EmotionDetectorTest, ReportsAFaceWhetherOrNotAnEmotionIsActive
)
{
    EmotionDetector detector(emotionModelDirectory());

    const auto result = detector.process(loadFaceFrame());

    EXPECT_TRUE(result.facePresent());
    EXPECT_EQ(result.status == EmotionStatus::Valid, !result.emotions.empty());
}

TEST(
    EmotionDetectorTest, KeepsHappinessThroughABriefFaceLoss
)
{
    EmotionDetector detector(emotionModelDirectory());
    const auto start = EmotionDetector::Clock::now();

    ASSERT_TRUE(detector.process(loadFaceFrame(), start).emotions.contains("happy"));
    EXPECT_TRUE(
        detector.process(makeBlankFrame(), start + std::chrono::milliseconds(100)).emotions.empty()
    );
    EXPECT_TRUE(detector.process(makeGreyscaleFaceFrame(), start + std::chrono::milliseconds(133))
                    .emotions.contains("happy"));
}

TEST(
    EmotionDetectorTest, UsesTheModelClasses
)
{
    const EmotionDetector detector(emotionModelDirectory());

    EXPECT_EQ(detector.classes().size(), 7U);
}

TEST(
    EmotionDetectorTest, ThrowsWhenModelConfigurationIsMissing
)
{
    EXPECT_THROW(EmotionDetector("missing-emotion-model-directory"), std::exception);
}

namespace
{

using Clock = EmotionDetector::Clock;

constexpr auto kFrameInterval = std::chrono::milliseconds(150);
constexpr int kFramesPerEmotion = 30;

auto expression(
    std::size_t variant
) -> cv::Mat
{
    auto face = loadFaceFrame();
    cv::Mat result;
    switch (variant)
    {
    case 0:
        return face;
    case 1:
        cv::flip(face, result, 1);
        return result;
    case 2:
        face.convertTo(result, -1, 1.0, 60.0);
        return result;
    case 3:
        face.convertTo(result, -1, 1.0, -60.0);
        return result;
    case 4:
        cv::cvtColor(face, result, cv::COLOR_BGR2GRAY);
        cv::cvtColor(result, result, cv::COLOR_GRAY2BGR);
        return result;
    case 5:
        cv::GaussianBlur(face, result, cv::Size(7, 7), 0.0);
        return result;
    default:
        face.convertTo(result, -1, 0.6, 50.0);
        return result;
    }
}

auto withNoise(
    const cv::Mat& frame, cv::RNG& random
) -> cv::Mat
{
    cv::Mat noise(frame.size(), CV_16SC3);
    random.fill(noise, cv::RNG::UNIFORM, -3, 4);
    cv::Mat noisy;
    frame.convertTo(noisy, CV_16SC3);
    noisy += noise;
    noisy.convertTo(noisy, CV_8UC3);
    return noisy;
}

auto calibrate(
    EmotionDetector& detector, Clock::time_point& now
) -> bool
{
    cv::RNG random(3);
    if (!detector.beginCalibration())
    {
        return false;
    }
    for (std::size_t label = 0; label < detector.classes().size(); ++label)
    {
        if (!detector.setCalibrationTarget(detector.classes().at(label), now))
        {
            return false;
        }
        const auto frame = expression(label);
        for (int index = 0; index < kFramesPerEmotion; ++index)
        {
            static_cast<void>(detector.process(withNoise(frame, random), now));
            now += kFrameInterval;
        }
    }
    return detector.finishCalibration();
}

auto settledEmotion(
    EmotionDetector& detector, const cv::Mat& frame, Clock::time_point& now
) -> std::string
{
    cv::RNG random(5);
    EmotionResult result;
    for (int index = 0; index < 10; ++index)
    {
        result = detector.process(withNoise(frame, random), now);
        now += kFrameInterval;
    }
    const auto strongest =
        std::ranges::max_element(result.emotions, {}, [](const auto& entry) -> float {
            return entry.second;
        });
    return strongest == result.emotions.end() ? std::string() : strongest->first;
}

class TemporaryModelDirectory
{
public:

    TemporaryModelDirectory()
    {
        std::filesystem::create_directories(path_ / "Emotions");
    }

    TemporaryModelDirectory(const TemporaryModelDirectory&) = delete;
    TemporaryModelDirectory(TemporaryModelDirectory&&) = delete;
    auto operator=(const TemporaryModelDirectory&) -> TemporaryModelDirectory& = delete;
    auto operator=(TemporaryModelDirectory&&) -> TemporaryModelDirectory& = delete;

    ~TemporaryModelDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    [[nodiscard]] auto path() const -> const std::filesystem::path&
    {
        return path_;
    }

private:

    std::filesystem::path path_ = std::filesystem::temp_directory_path() /
                                  (std::string("ufeel-emotion-detector-") +
                                   ::testing::UnitTest::GetInstance()->current_test_info()->name() +
                                   "-" + std::to_string(Clock::now().time_since_epoch().count()));
};

} // namespace

TEST(
    EmotionDetectorCalibrationTest, LearnsThePlayersOwnExpressions
)
{
    EmotionDetector detector(emotionModelDirectory());
    auto now = Clock::now();

    ASSERT_TRUE(calibrate(detector, now))
        << emotionCalibrationFailureReasonToString(detector.calibrationDiagnostics().failureReason);

    EXPECT_TRUE(detector.isCalibrated());
    EXPECT_GT(detector.calibrationDiagnostics().meanAccuracy, 0.9);
    for (std::size_t label = 0; label < detector.classes().size(); ++label)
    {
        EXPECT_EQ(settledEmotion(detector, expression(label), now), detector.classes().at(label));
    }
}

TEST(
    EmotionDetectorCalibrationTest, ReportsCalibratingInsteadOfEmotionsWhileRecording
)
{
    EmotionDetector detector(emotionModelDirectory());
    ASSERT_TRUE(detector.beginCalibration());

    const auto result = detector.process(loadFaceFrame());

    EXPECT_EQ(result.status, EmotionStatus::Calibrating);
    EXPECT_TRUE(result.facePresent());
    EXPECT_TRUE(result.emotions.empty());
    EXPECT_EQ(detector.process(makeBlankFrame()).status, EmotionStatus::FaceUnavailable);
}

TEST(
    EmotionDetectorCalibrationTest, SamplesAfterTheSettleTimeAtTheSampleRate
)
{
    EmotionDetector detector(emotionModelDirectory());
    cv::RNG random(9);
    const auto start = Clock::now();
    ASSERT_TRUE(detector.beginCalibration());
    ASSERT_TRUE(detector.setCalibrationTarget("happy", start));
    const auto samplesAt = [&](std::chrono::milliseconds offset) -> std::uint32_t {
        static_cast<void>(detector.process(withNoise(loadFaceFrame(), random), start + offset));
        return detector.calibrationProgress().samplesForCurrentTarget;
    };

    EXPECT_EQ(samplesAt(std::chrono::milliseconds(900)), 0U);
    EXPECT_EQ(samplesAt(std::chrono::milliseconds(1000)), 1U);
    EXPECT_EQ(samplesAt(std::chrono::milliseconds(1050)), 1U);
    EXPECT_EQ(samplesAt(std::chrono::milliseconds(1125)), 2U);

    const auto progress = detector.calibrationProgress();
    EXPECT_EQ(progress.targetCount, detector.classes().size());
    EXPECT_EQ(progress.requiredSamplesPerTarget, EMOTION_CALIBRATION_MINIMUM_SAMPLES_PER_TARGET);
    EXPECT_EQ(progress.targetsWithEnoughSamples, 0U);
}

TEST(
    EmotionDetectorCalibrationTest, AcceptsOnlyModelEmotionsWhileCalibrating
)
{
    EmotionDetector detector(emotionModelDirectory());

    EXPECT_FALSE(detector.setCalibrationTarget("happy"));
    ASSERT_TRUE(detector.beginCalibration());
    EXPECT_FALSE(detector.setCalibrationTarget("joy"));
    EXPECT_TRUE(detector.setCalibrationTarget("HaPpY"));
}

TEST(
    EmotionDetectorCalibrationTest, KeepsTheGeneralModelWhenCalibrationFailsOrIsCancelled
)
{
    EmotionDetector detector(emotionModelDirectory());
    auto now = Clock::now();
    cv::RNG random(11);
    ASSERT_TRUE(detector.beginCalibration());
    ASSERT_TRUE(detector.setCalibrationTarget("happy", now));
    for (int index = 0; index < kFramesPerEmotion; ++index)
    {
        static_cast<void>(detector.process(withNoise(loadFaceFrame(), random), now));
        now += kFrameInterval;
    }

    EXPECT_FALSE(detector.finishCalibration());
    EXPECT_EQ(
        detector.calibrationDiagnostics().failureReason,
        EmotionCalibrationFailureReason::MissingEmotions
    );
    EXPECT_FALSE(detector.isCalibrated());
    EXPECT_EQ(settledEmotion(detector, loadFaceFrame(), now), "happy");

    ASSERT_TRUE(detector.beginCalibration());
    detector.cancelCalibration();
    EXPECT_FALSE(detector.finishCalibration());
    EXPECT_EQ(
        detector.calibrationDiagnostics().failureReason,
        EmotionCalibrationFailureReason::NotCalibrating
    );
}

TEST(
    EmotionDetectorCalibrationTest, ClearingReturnsToTheGeneralModel
)
{
    EmotionDetector detector(emotionModelDirectory());
    auto now = Clock::now();
    ASSERT_TRUE(calibrate(detector, now));

    detector.clearCalibration();

    EXPECT_FALSE(detector.isCalibrated());
    EXPECT_EQ(settledEmotion(detector, loadFaceFrame(), now), "happy");
}

TEST(
    EmotionDetectorCalibrationTest, ReloadsSavedProfilesOfTheSameModel
)
{
    const TemporaryModelDirectory directory;
    const auto profile = (directory.path() / "emotion-profile.txt").string();
    EmotionDetector calibrated(emotionModelDirectory());
    auto now = Clock::now();
    ASSERT_TRUE(calibrate(calibrated, now));
    ASSERT_TRUE(calibrated.saveCalibrationProfile(profile));

    EmotionDetector detector(emotionModelDirectory());
    EXPECT_FALSE(detector.saveCalibrationProfile(profile));
    ASSERT_TRUE(detector.loadCalibrationProfile(profile));

    EXPECT_TRUE(detector.isCalibrated());
    EXPECT_EQ(settledEmotion(detector, expression(3), now), detector.classes().at(3));
}

TEST(
    EmotionDetectorCalibrationTest, RefusesModelsWithoutFeatures
)
{
    const TemporaryModelDirectory directory;
    const auto emotions = emotionModelDirectory() / "Emotions";
    auto spec = nlohmann::json::parse(std::ifstream(emotions / "emotion_model.json"));
    spec.erase("features");
    std::ofstream(directory.path() / "Emotions" / "emotion_model.json") << spec.dump();
    for (const char* file : {"emotion_model.onnx", "face_detection_yunet_2023mar.onnx"})
    {
        std::filesystem::create_symlink(emotions / file, directory.path() / "Emotions" / file);
    }
    EmotionDetector detector(directory.path());

    EXPECT_FALSE(detector.beginCalibration());
    EXPECT_EQ(
        detector.calibrationDiagnostics().failureReason,
        EmotionCalibrationFailureReason::UnsupportedModel
    );
    auto now = Clock::now();
    EXPECT_EQ(settledEmotion(detector, loadFaceFrame(), now), "happy");
}

TEST(
    EmotionDetectorCalibrationTest, PreviewsDoNotRecordCalibrationSamples
)
{
    EmotionDetector detector(emotionModelDirectory());
    const auto start = Clock::now();
    ASSERT_TRUE(detector.beginCalibration());
    ASSERT_TRUE(detector.setCalibrationTarget("happy", start));

    EXPECT_EQ(
        detector.preview(loadFaceFrame(), start + std::chrono::seconds(2)).status,
        EmotionStatus::Calibrating
    );
    EXPECT_EQ(detector.calibrationProgress().samplesForCurrentTarget, 0U);

    static_cast<void>(detector.process(loadFaceFrame(), start + std::chrono::seconds(2)));
    EXPECT_EQ(detector.calibrationProgress().samplesForCurrentTarget, 1U);
}

TEST(
    EmotionDetectorTest, PreviewMatchesProcessingWithoutAdvancingTheTracker
)
{
    EmotionDetector detector(emotionModelDirectory());
    const auto start = Clock::now();

    const auto preview = detector.preview(loadFaceFrame(), start);
    static_cast<void>(detector.preview(makeBlankFrame(), start + std::chrono::seconds(5)));
    const auto processed = detector.process(loadFaceFrame(), start);

    EXPECT_EQ(preview.status, processed.status);
    EXPECT_EQ(preview.emotions, processed.emotions);
}
