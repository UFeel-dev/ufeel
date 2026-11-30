#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Calibration/EyeTrackingCalibrationResult.hpp"
#include "ufeel/Model/EyeTrackingCalibration.hpp"

#include <gtest/gtest.h>
#include <string>

TEST(
    EyeTrackingCalibrationResultTest, DescribesSuccesses
)
{
    const auto withoutStore = ufeel::EyeTrackingCalibrationResult::success(false, false);
    const auto saved = ufeel::EyeTrackingCalibrationResult::success(true, true);
    const auto unsaved = ufeel::EyeTrackingCalibrationResult::success(false, true);

    EXPECT_EQ(withoutStore.outcome, ufeel::CalibrationOutcome::Succeeded);
    EXPECT_EQ(withoutStore.message, "Eye tracking calibrated");
    EXPECT_TRUE(saved.profileSaved);
    EXPECT_EQ(saved.message, "Eye tracking calibrated and profile saved");
    EXPECT_EQ(unsaved.message, "Eye tracking calibrated, but the profile could not be saved");
}

TEST(
    EyeTrackingCalibrationResultTest, KeepsFailureDiagnostics
)
{
    const ufeel::EyeTrackingCalibrationDiagnostics diagnostics{
        .failureReason = ufeel::EyeTrackingCalibrationFailureReason::RegressionFailed,
    };

    const auto result = ufeel::EyeTrackingCalibrationResult::failure(diagnostics);

    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Failed);
    if (!result.diagnostics.has_value())
    {
        FAIL() << "a failure keeps its diagnostics";
    }
    EXPECT_EQ(
        result.diagnostics->failureReason,
        ufeel::EyeTrackingCalibrationFailureReason::RegressionFailed
    );
    EXPECT_TRUE(result.message.starts_with(
        "Failure: The calibration model could not be fitted. Repeat calibration."
    ));
}

TEST(
    EyeTrackingCalibrationResultTest, DescribesCancellations
)
{
    const auto result = ufeel::EyeTrackingCalibrationResult::cancelled();

    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Cancelled);
    EXPECT_FALSE(result.diagnostics.has_value());
    EXPECT_EQ(result.message, "Eye tracking calibration cancelled");
}
