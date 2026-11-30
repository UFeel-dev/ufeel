#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Calibration/EmotionCalibrationResult.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"

#include <gtest/gtest.h>
#include <optional>

TEST(
    EmotionCalibrationResultTest, DescribesSuccessesAndTheHardestEmotion
)
{
    const ufeel::EmotionCalibrationDiagnostics diagnostics{.meanAccuracy = 0.9F};

    EXPECT_EQ(
        ufeel::EmotionCalibrationResult::success(false, false, diagnostics, std::nullopt).message,
        "Emotions calibrated"
    );
    EXPECT_EQ(
        ufeel::EmotionCalibrationResult::success(false, true, diagnostics, std::nullopt).message,
        "Emotions calibrated, but the profile could not be saved"
    );

    const auto result =
        ufeel::EmotionCalibrationResult::success(true, true, diagnostics, ufeel::Emotion::Fearful);
    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Succeeded);
    EXPECT_TRUE(result.profileSaved);
    EXPECT_EQ(result.hardestEmotion, ufeel::Emotion::Fearful);
    EXPECT_EQ(
        result.message,
        "Emotions calibrated and profile saved. Fearful was hard to tell apart: recalibrate with a "
        "clearer expression"
    );
}

TEST(
    EmotionCalibrationResultTest, KeepsFailureDiagnosticsAndDescribesCancellations
)
{
    const ufeel::EmotionCalibrationDiagnostics diagnostics{
        .failureReason = ufeel::EmotionCalibrationFailureReason::MissingEmotions,
        .targetCount = 7,
        .targetsWithEnoughSamples = 5,
    };

    const auto failure = ufeel::EmotionCalibrationResult::failure(diagnostics);
    EXPECT_EQ(failure.outcome, ufeel::CalibrationOutcome::Failed);
    ASSERT_TRUE(failure.diagnostics.has_value());
    EXPECT_EQ(failure.diagnostics.value().targetsWithEnoughSamples, 5);
    EXPECT_EQ(
        failure.message,
        "Failure: Some emotions were not recorded. Repeat emotion calibration.\n"
        "Emotions with enough samples: 5/7"
    );

    const auto cancelled = ufeel::EmotionCalibrationResult::cancelled();
    EXPECT_EQ(cancelled.outcome, ufeel::CalibrationOutcome::Cancelled);
    EXPECT_EQ(cancelled.message, "Emotion calibration cancelled");
}
