#include "EyeTracking/EyeGazeDirection.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace
{

auto makeGridTargets(
    float minimumX = 0.1F,
    float middleX = 0.5F,
    float maximumX = 0.9F,
    float minimumY = 0.1F,
    float middleY = 0.5F,
    float maximumY = 0.9F
) -> std::vector<EyeTrackingCalibrationTarget>
{
    const std::array<float, 3> xs{minimumX, middleX, maximumX};
    const std::array<float, 3> ys{minimumY, middleY, maximumY};
    std::vector<EyeTrackingCalibrationTarget> targets;

    for (const auto y : ys)
    {
        for (const auto x : xs)
        {
            EyeTrackingCalibrationTarget target{.target = {x, y}};
            for (std::size_t sampleIndex = 0; sampleIndex < GAZE_MINIMUM_SAMPLES_PER_TARGET + 1;
                 ++sampleIndex)
            {
                EyeTrackingFeatureVector features{};
                const double variation = static_cast<double>(sampleIndex) * 0.0001;
                features.at(0) = static_cast<double>(x) + variation;
                features.at(1) = static_cast<double>(y) - variation;
                target.samples.push_back(features);
            }
            auto outlier = target.samples.front();
            outlier.at(0) += 1000.0;
            target.samples.push_back(outlier);
            auto invalidSample = target.samples.front();
            invalidSample.at(0) = std::numeric_limits<double>::quiet_NaN();
            target.samples.push_back(invalidSample);
            targets.push_back(std::move(target));
        }
    }

    return targets;
}

auto makeProfileContent(
    const std::string& header,
    const std::string& means,
    const std::string& scales,
    const std::string& coefficients,
    const std::string& trailing = {}
) -> std::string
{
    return header + '\n' + means + '\n' + scales + '\n' + coefficients + '\n' + trailing;
}

auto repeatedValues(
    std::size_t count, const std::string& value
) -> std::string
{
    std::ostringstream output;
    for (std::size_t index = 0; index < count; ++index)
    {
        output << value << ' ';
    }

    return output.str();
}

class EyeTrackingCalibrationModelTest : public ::testing::Test
{
protected:

    static auto profilePath() -> std::filesystem::path
    {
        const auto* info = ::testing::UnitTest::GetInstance()->current_test_info();
        return std::filesystem::temp_directory_path() /
               (std::string("ufeel-eye-tracking-profile-") + info->name() + ".dat");
    }

    void TearDown() override
    {
        std::error_code error;
        std::filesystem::remove(profilePath(), error);
        std::filesystem::remove(profilePath().string() + ".tmp", error);
        std::filesystem::remove(profilePath().string() + ".bak", error);
    }
};

} // namespace

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsTooFewTargetsAndReportsDiagnostics
)
{
    EyeTrackingCalibrationDiagnostics diagnostics;
    const auto model = EyeTrackingCalibrationModel::fit({}, &diagnostics);

    EXPECT_FALSE(model);
    EXPECT_EQ(diagnostics.failureReason, EyeTrackingCalibrationFailureReason::TooFewValidTargets);
    EXPECT_EQ(diagnostics.inputTargetCount, 0U);
    EXPECT_EQ(diagnostics.minimumRetainedSamples, 0U);
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsInvalidTargetsAndInsufficientSamples
)
{
    auto targets = makeGridTargets();
    targets.front().target.x = std::numeric_limits<float>::quiet_NaN();
    targets.back().samples.clear();

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(diagnostics.invalidTargetCount, 1U);
    EXPECT_EQ(diagnostics.targetsWithInsufficientRawSamples, 1U);
    EXPECT_EQ(diagnostics.failureReason, EyeTrackingCalibrationFailureReason::InsufficientSamples);
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsEveryInvalidTargetCoordinate
)
{
    auto targets = makeGridTargets();

    auto target = targets.front();
    target.target.x = std::numeric_limits<float>::quiet_NaN();
    targets.push_back(target);
    target = targets.front();
    target.target.y = std::numeric_limits<float>::quiet_NaN();
    targets.push_back(target);
    target.target = {-0.1F, 0.5F};
    targets.push_back(target);
    target.target = {1.1F, 0.5F};
    targets.push_back(target);
    target.target = {0.5F, -0.1F};
    targets.push_back(target);
    target.target = {0.5F, 1.1F};
    targets.push_back(target);

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_TRUE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(diagnostics.invalidTargetCount, 6U);
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsTargetsWithoutFiniteSamples
)
{
    auto targets = makeGridTargets();
    for (auto& sample : targets.front().samples)
    {
        sample.fill(std::numeric_limits<double>::quiet_NaN());
    }

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(diagnostics.targetsWithInsufficientRetainedSamples, 1U);
    EXPECT_EQ(diagnostics.failureReason, EyeTrackingCalibrationFailureReason::InsufficientSamples);
}

TEST_F(
    EyeTrackingCalibrationModelTest, RetainsSamplesEvenWhenRawCountIsBelowRequirement
)
{
    auto targets = makeGridTargets();
    targets.front().samples.resize(GAZE_MINIMUM_SAMPLES_PER_TARGET - 1);

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(diagnostics.targetsWithEnoughRetainedSamples, 9U);
    EXPECT_EQ(diagnostics.targetsWithInsufficientRawSamples, 1U);
    EXPECT_EQ(diagnostics.failureReason, EyeTrackingCalibrationFailureReason::InsufficientSamples);
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsInsufficientHorizontalCoverage
)
{
    const auto targets = makeGridTargets(0.4F, 0.5F, 0.6F);
    EyeTrackingCalibrationDiagnostics diagnostics;

    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(
        diagnostics.failureReason,
        EyeTrackingCalibrationFailureReason::InsufficientHorizontalCoverage
    );
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsInsufficientVerticalCoverage
)
{
    const auto targets = makeGridTargets(0.1F, 0.5F, 0.9F, 0.4F, 0.5F, 0.6F);
    EyeTrackingCalibrationDiagnostics diagnostics;

    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(
        diagnostics.failureReason, EyeTrackingCalibrationFailureReason::InsufficientVerticalCoverage
    );
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsInsufficientSpatialGridCoverage
)
{
    auto targets = makeGridTargets();
    std::erase_if(targets, [](const EyeTrackingCalibrationTarget& target) -> bool {
        return target.target.x == 0.1F && (target.target.y == 0.1F || target.target.y == 0.5F);
    });
    auto additionalBottomTarget = targets.front();
    additionalBottomTarget.target = {0.6F, 0.1F};
    targets.push_back(std::move(additionalBottomTarget));
    auto additionalMiddleTarget = targets.front();
    additionalMiddleTarget.target = {0.6F, 0.5F};
    targets.push_back(std::move(additionalMiddleTarget));
    EyeTrackingCalibrationDiagnostics diagnostics;

    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(
        diagnostics.failureReason,
        EyeTrackingCalibrationFailureReason::InsufficientSpatialGridCoverage
    );
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsCalibrationWithUnpredictiveSamples
)
{
    auto targets = makeGridTargets();
    for (auto& target : targets)
    {
        for (auto& sample : target.samples)
        {
            sample.fill(0.0);
        }
    }

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_TRUE(diagnostics.meanErrorExceeded);
    EXPECT_EQ(
        diagnostics.failureReason,
        EyeTrackingCalibrationFailureReason::CrossValidationMeanErrorExceeded
    );
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsCalibrationWhenOnlyMaximumErrorExceedsLimit
)
{
    auto targets = makeGridTargets();
    targets.front().samples = targets.back().samples;

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_FALSE(diagnostics.meanErrorExceeded);
    EXPECT_TRUE(diagnostics.maximumErrorExceeded);
    EXPECT_EQ(
        diagnostics.failureReason,
        EyeTrackingCalibrationFailureReason::CrossValidationMaxErrorExceeded
    );
}

TEST_F(
    EyeTrackingCalibrationModelTest, RetainsQuantizedJitterAndRejectsOutliers
)
{
    auto targets = makeGridTargets();
    for (auto& target : targets)
    {
        target.samples.resize(GAZE_MINIMUM_SAMPLES_PER_TARGET + 1);
        for (std::size_t index = 0; index < target.samples.size(); ++index)
        {
            auto& sample = target.samples.at(index);
            sample.at(0) = static_cast<double>(target.target.x) + (index % 5 < 2 ? 0.04 : 0.0);
            sample.at(1) = static_cast<double>(target.target.y) + ((index * 3) % 5 < 2 ? 0.1 : 0.0);
        }
        auto outlier = target.samples.front();
        outlier.at(2) = 1000.0;
        target.samples.push_back(outlier);
    }

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_TRUE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(diagnostics.minimumRetainedSamples, GAZE_MINIMUM_SAMPLES_PER_TARGET + 1);
    EXPECT_EQ(diagnostics.maximumRetainedSamples, GAZE_MINIMUM_SAMPLES_PER_TARGET + 1);
}

TEST_F(
    EyeTrackingCalibrationModelTest, FitsPredictsAndRoundTripsCalibrationProfile
)
{
    auto targets = makeGridTargets();
    EyeTrackingCalibrationDiagnostics diagnostics;
    auto model = EyeTrackingCalibrationModel::fit(targets, &diagnostics);

    if (!model)
    {
        FAIL() << "Calibration fit unexpectedly failed";
        return;
    }

    EXPECT_TRUE(model->isValid());
    EXPECT_EQ(diagnostics.failureReason, EyeTrackingCalibrationFailureReason::None);
    EXPECT_EQ(diagnostics.crossValidationTargetsEvaluated, targets.size());
    EXPECT_GE(model->confidence(), 0.0F);
    EXPECT_LE(model->confidence(), 1.0F);
    EXPECT_EQ(diagnostics.minimumRetainedSamples, GAZE_MINIMUM_SAMPLES_PER_TARGET + 1);

    EyeTrackingFeatureVector features{};
    features.at(0) = 0.5;
    features.at(1) = 0.5;
    const auto prediction = model->predict(features);
    if (!prediction)
    {
        FAIL() << "Calibration prediction unexpectedly failed";
        return;
    }

    EXPECT_NEAR(prediction->x, 0.5F, 0.05F);
    EXPECT_NEAR(prediction->y, 0.5F, 0.05F);

    EXPECT_TRUE(model->save(profilePath().string()));
    EyeTrackingCalibrationModel loaded;
    ASSERT_TRUE(loaded.load(profilePath().string()));
    EXPECT_TRUE(loaded.isValid());
    const auto loadedPrediction = loaded.predict(features);
    if (!loadedPrediction)
    {
        FAIL() << "Loaded calibration prediction unexpectedly failed";
        return;
    }

    EXPECT_NEAR(loadedPrediction->x, prediction->x, 1.0e-5F);
    EXPECT_NEAR(loadedPrediction->y, prediction->y, 1.0e-5F);
}

TEST_F(
    EyeTrackingCalibrationModelTest, LoadsValidTemporaryOrBackupProfiles
)
{
    auto model = EyeTrackingCalibrationModel::fit(makeGridTargets());
    if (!model)
    {
        FAIL() << "Calibration fit unexpectedly failed";
        return;
    }

    ASSERT_TRUE(model->save(profilePath().string()));

    const auto temporaryPath = std::filesystem::path(profilePath().string() + ".tmp");
    const auto backupPath = std::filesystem::path(profilePath().string() + ".bak");
    std::filesystem::copy_file(profilePath(), temporaryPath);
    {
        std::ofstream corrupt(profilePath(), std::ios::trunc);
        corrupt << "invalid profile\n";
    }

    EyeTrackingCalibrationModel loadedFromTemporary;
    ASSERT_TRUE(loadedFromTemporary.load(profilePath().string()));
    EXPECT_TRUE(loadedFromTemporary.isValid());

    std::filesystem::remove(temporaryPath);
    ASSERT_TRUE(model->save(profilePath().string()));
    std::filesystem::copy_file(profilePath(), backupPath);
    {
        std::ofstream corrupt(profilePath(), std::ios::trunc);
        corrupt << "invalid profile\n";
    }
    EyeTrackingCalibrationModel loadedFromBackup;
    EXPECT_TRUE(loadedFromBackup.load(profilePath().string()));
    EXPECT_TRUE(loadedFromBackup.isValid());
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsUnwritableAndMalformedProfiles
)
{
    auto model = EyeTrackingCalibrationModel::fit(makeGridTargets());
    if (!model)
    {
        FAIL() << "Calibration fit unexpectedly failed";
        return;
    }

    EXPECT_FALSE(model->save((profilePath() / "profile.dat").string()));

    {
        std::ofstream malformed(profilePath(), std::ios::trunc);
        ASSERT_TRUE(malformed);
        malformed << "UFEEL_GAZE_PROFILE 999 " << GAZE_FEATURE_COUNT << " 0.1\n";
    }

    EyeTrackingCalibrationModel loaded;
    EXPECT_FALSE(loaded.load(profilePath().string()));
    EXPECT_FALSE(loaded.isValid());
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsMalformedProfileFields
)
{
    const auto header = "UFEEL_GAZE_PROFILE 6 " + std::to_string(GAZE_FEATURE_COUNT) + " 0.1";
    const auto means = repeatedValues(GAZE_FEATURE_COUNT, "0");
    const auto scales = repeatedValues(GAZE_FEATURE_COUNT, "1");
    const auto coefficients = repeatedValues((GAZE_FEATURE_COUNT + 1) * 2, "0");
    const auto validProfile = makeProfileContent(header, means, scales, coefficients, "0");
    const auto previousVersion =
        "UFEEL_GAZE_PROFILE 5 " + std::to_string(GAZE_FEATURE_COUNT) + " 0.1";

    const std::vector<std::string> malformedProfiles{
        "truncated header",
        makeProfileContent("INVALID_SIGNATURE 3 8 0.1", means, scales, coefficients),
        makeProfileContent("UFEEL_GAZE_PROFILE 3 8 0.1", means, scales, coefficients),
        makeProfileContent("UFEEL_GAZE_PROFILE 4 1 0.1", means, scales, coefficients),
        makeProfileContent("UFEEL_GAZE_PROFILE 4 8 -0.1", means, scales, coefficients),
        makeProfileContent("UFEEL_GAZE_PROFILE 4 8 0.5", means, scales, coefficients),
        makeProfileContent(header, "1e7 " + means, scales, coefficients),
        makeProfileContent(header, "0", scales, coefficients),
        makeProfileContent(header, means, "0 " + scales, coefficients),
        makeProfileContent(header, means, "1e7 " + scales, coefficients),
        makeProfileContent(header, means, scales, "1e7 " + coefficients),
        makeProfileContent(header, means, scales, coefficients, "0 extra"),
        makeProfileContent(previousVersion, means, scales, coefficients, "0"),
    };

    for (const auto& contents : malformedProfiles)
    {
        {
            std::ofstream profile(profilePath(), std::ios::trunc);
            ASSERT_TRUE(profile);
            profile << contents;
        }

        EyeTrackingCalibrationModel loaded;
        EXPECT_FALSE(loaded.load(profilePath().string()));
        EXPECT_FALSE(loaded.isValid());
    }

    {
        std::ofstream profile(profilePath(), std::ios::trunc);
        ASSERT_TRUE(profile);
        profile << validProfile;
    }

    EyeTrackingCalibrationModel loaded;
    EXPECT_TRUE(loaded.load(profilePath().string()));
    EXPECT_FALSE(loaded.gazeRange().has_value());
}

TEST_F(
    EyeTrackingCalibrationModelTest, PersistsGazeRange
)
{
    auto model = EyeTrackingCalibrationModel::fit(makeGridTargets());
    ASSERT_TRUE(model.has_value());
    model.value().setGazeRange(
        EyeGazeRange{.neutralX = 0.01, .neutralY = -0.02, .rangeX = 0.1, .rangeY = 0.06}
    );
    ASSERT_TRUE(model.value().save(profilePath().string()));

    EyeTrackingCalibrationModel loaded;
    ASSERT_TRUE(loaded.load(profilePath().string()));
    ASSERT_TRUE(loaded.gazeRange().has_value());
    EXPECT_DOUBLE_EQ(loaded.gazeRange().value().neutralY, -0.02);
    EXPECT_DOUBLE_EQ(loaded.gazeRange().value().rangeX, 0.1);

    model.value().setGazeRange(std::nullopt);
    ASSERT_TRUE(model.value().save(profilePath().string()));
    ASSERT_TRUE(loaded.load(profilePath().string()));
    EXPECT_FALSE(loaded.gazeRange().has_value());

    const auto header = "UFEEL_GAZE_PROFILE 6 " + std::to_string(GAZE_FEATURE_COUNT) + " 0.1";
    const auto means = repeatedValues(GAZE_FEATURE_COUNT, "0");
    const auto scales = repeatedValues(GAZE_FEATURE_COUNT, "1");
    const auto coefficients = repeatedValues((GAZE_FEATURE_COUNT + 1) * 2, "0");
    for (const auto* gazeLine : {"", "2", "1 0 0 0", "1 0 0 0 -0.1", "1 0 0 nan 0.1"})
    {
        {
            std::ofstream profile(profilePath(), std::ios::trunc);
            ASSERT_TRUE(profile);
            profile << makeProfileContent(header, means, scales, coefficients, gazeLine);
        }
        EyeTrackingCalibrationModel malformed;
        EXPECT_FALSE(malformed.load(profilePath().string())) << gazeLine;
    }
}

TEST_F(
    EyeTrackingCalibrationModelTest, SaveRejectsFilesystemErrors
)
{
    auto model = EyeTrackingCalibrationModel::fit(makeGridTargets());
    if (!model)
    {
        FAIL() << "Calibration fit unexpectedly failed";
        return;
    }

    const auto temporaryPath = std::filesystem::path(profilePath().string() + ".tmp");
    std::filesystem::create_directories(temporaryPath / "child");
    EXPECT_FALSE(model->save(profilePath().string()));
    std::filesystem::remove_all(temporaryPath);

    ASSERT_TRUE(model->save(profilePath().string()));
    const auto backupPath = std::filesystem::path(profilePath().string() + ".bak");
    std::filesystem::create_directories(backupPath / "child");
    EXPECT_FALSE(model->save(profilePath().string()));
    std::filesystem::remove_all(backupPath);
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsInvalidPredictionAndProfileInputs
)
{
    EyeTrackingCalibrationModel model;
    EyeTrackingFeatureVector features{};

    EXPECT_FALSE(model.isValid());
    EXPECT_FLOAT_EQ(model.confidence(), 0.0F);
    EXPECT_FALSE(model.predict(features));
    EXPECT_FALSE(model.save(""));
    EXPECT_FALSE(model.save(profilePath().string()));
    EXPECT_FALSE(model.load(""));
    EXPECT_FALSE(model.load(profilePath().string()));

    auto targets = makeGridTargets();
    auto fitted = EyeTrackingCalibrationModel::fit(targets);
    if (!fitted)
    {
        FAIL() << "Calibration fit unexpectedly failed";
        return;
    }

    features.at(0) = std::numeric_limits<double>::infinity();
    EXPECT_FALSE(fitted->predict(features));
}

TEST_F(
    EyeTrackingCalibrationModelTest, ConvertsEveryFailureReasonToText
)
{
    const std::array reasons{
        EyeTrackingCalibrationFailureReason::None,
        EyeTrackingCalibrationFailureReason::NotCalibrating,
        EyeTrackingCalibrationFailureReason::TooFewValidTargets,
        EyeTrackingCalibrationFailureReason::InsufficientSamples,
        EyeTrackingCalibrationFailureReason::InsufficientHorizontalCoverage,
        EyeTrackingCalibrationFailureReason::InsufficientVerticalCoverage,
        EyeTrackingCalibrationFailureReason::InsufficientSpatialGridCoverage,
        EyeTrackingCalibrationFailureReason::RegressionFailed,
        EyeTrackingCalibrationFailureReason::CrossValidationMeanErrorExceeded,
        EyeTrackingCalibrationFailureReason::CrossValidationMaxErrorExceeded,
        EyeTrackingCalibrationFailureReason::InvalidCrossValidationResult,
    };

    for (const auto reason : reasons)
    {
        EXPECT_NE(eyeTrackingCalibrationFailureReasonToString(reason), nullptr);
        EXPECT_NE(std::string(eyeTrackingCalibrationFailureReasonToString(reason)).size(), 0U);
    }

    EXPECT_STREQ(
        eyeTrackingCalibrationFailureReasonToString(
            static_cast<EyeTrackingCalibrationFailureReason>(255)
        ),
        "Unknown eye-tracking calibration failure"
    );
}
