#include "EyeTracking/EyeAnatomy.hpp"
#include "EyeTracking/EyeTrackingCalibrationModel.hpp"
#include "EyeTracking/EyeTrackingGeometry.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <limits>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace
{

constexpr double REFERENCE_SCALE = 0.1;

struct HeadState
{
    double yaw = 0.0;
    double pitch = 0.0;
    double scale = REFERENCE_SCALE;
};

auto featuresFor(
    cv::Point2f target, const HeadState& head = {}, double gainX = 1.0, double gainY = 1.0
) -> EyeTrackingFeatures
{
    double const distance = REFERENCE_SCALE / head.scale;
    double const tangentX = -0.8 * (static_cast<double>(target.x) - 0.5) / distance;
    double const tangentY = ((0.5 * (static_cast<double>(target.y) - 0.5)) + 0.3) / distance;
    double const yaw = std::atan(tangentX);
    double const pitch = std::atan(tangentY * std::cos(yaw));
    return {
        .eyeX = (yaw - head.yaw) / gainX,
        .eyeY = (pitch - head.pitch) / gainY,
        .headX = head.yaw,
        .headY = head.pitch,
        .rayX = 0.0,
        .rayY = 0.0,
        .scale = head.scale,
    };
}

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
                auto features = featuresFor(target.target);
                const double variation = (static_cast<double>(sampleIndex % 5) - 2.0) * 0.001;
                features.eyeX += variation;
                features.eyeY -= variation;
                target.samples.push_back(features);
            }
            auto outlier = target.samples.front();
            outlier.eyeX += 1.0;
            target.samples.push_back(outlier);
            auto invalidSample = target.samples.front();
            invalidSample.eyeX = std::numeric_limits<double>::quiet_NaN();
            target.samples.push_back(invalidSample);
            targets.push_back(std::move(target));
        }
    }

    return targets;
}

void addHeadMovement(
    std::vector<EyeTrackingCalibrationTarget>& targets, double gainX, double gainY
)
{
    auto& center = targets.at(4);
    for (int index = 0; index < 120; ++index)
    {
        HeadState const head{
            .yaw = 0.2 * std::sin(index * 0.21),
            .pitch = 0.12 * std::sin(index * 0.33),
        };
        center.samples.push_back(featuresFor(center.target, head, gainX, gainY));
    }
}

auto withGain(
    std::vector<EyeTrackingCalibrationTarget> targets, double gainX, double gainY
) -> std::vector<EyeTrackingCalibrationTarget>
{
    for (auto& target : targets)
    {
        for (auto& sample : target.samples)
        {
            sample.eyeX /= gainX;
            sample.eyeY /= gainY;
        }
    }
    return targets;
}

void expectNear(
    const std::optional<cv::Point2f>& prediction, cv::Point2f target, float tolerance
)
{
    ASSERT_TRUE(prediction.has_value());
    EXPECT_NEAR(prediction.value().x, target.x, tolerance);
    EXPECT_NEAR(prediction.value().y, target.y, tolerance);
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

    static void writeProfile(
        const std::string& contents
    )
    {
        std::ofstream profile(profilePath(), std::ios::trunc);
        profile << contents;
    }

    void TearDown() override
    {
        std::error_code error;
        std::filesystem::remove(profilePath(), error);
        std::filesystem::remove(profilePath().string() + ".tmp", error);
        std::filesystem::remove(profilePath().string() + ".bak", error);
    }
};

auto anatomy() -> EyeAnatomy
{
    return {
        .eyeballs =
            {Eyeball{.center = {0.5, 0.4, -0.1}, .radius = 0.16},
             Eyeball{.center = {-0.5, 0.4, -0.1}, .radius = 0.17}},
        .restingYaw = {0.07, -0.05},
        .restingPitch = -0.8,
    };
}

auto fitWithAnatomy() -> std::optional<EyeTrackingCalibrationModel>
{
    auto model = EyeTrackingCalibrationModel::fit(makeGridTargets());
    if (model)
    {
        model->setAnatomy(anatomy());
    }
    return model;
}

auto validProfileBody() -> std::string
{
    return "0.1 1 1\n0 0 1 1\n0.5 0.1 0 0 0 0\n0.5 0 0.1 0 0 0\n";
}

auto validAnatomy() -> std::string
{
    return "0.5 0.4 -0.1 0.16\n-0.5 0.4 -0.1 0.16\n0.07 -0.05 0.01\n";
}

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
    for (auto const coordinates : {
             cv::Point2f{-0.1F, 0.5F},
             cv::Point2f{1.1F, 0.5F},
             cv::Point2f{0.5F, -0.1F},
             cv::Point2f{0.5F, 1.1F},
         })
    {
        target.target = coordinates;
        targets.push_back(target);
    }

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
        sample.scale = std::numeric_limits<double>::quiet_NaN();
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
    for (auto const coordinates : {cv::Point2f{0.6F, 0.1F}, cv::Point2f{0.6F, 0.5F}})
    {
        EyeTrackingCalibrationTarget additional{.target = coordinates};
        additional.samples.assign(GAZE_MINIMUM_SAMPLES_PER_TARGET, featuresFor(coordinates));
        targets.push_back(std::move(additional));
    }
    EyeTrackingCalibrationDiagnostics diagnostics;

    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(
        diagnostics.failureReason,
        EyeTrackingCalibrationFailureReason::InsufficientSpatialGridCoverage
    );
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsSamplesThatDoNotFollowTheTargets
)
{
    auto targets = makeGridTargets();
    for (auto& target : targets)
    {
        for (auto& sample : target.samples)
        {
            sample = featuresFor({0.5F, 0.5F});
        }
    }

    EyeTrackingCalibrationDiagnostics diagnostics;
    EXPECT_FALSE(EyeTrackingCalibrationModel::fit(targets, &diagnostics));
    EXPECT_EQ(diagnostics.failureReason, EyeTrackingCalibrationFailureReason::RegressionFailed);

    targets = makeGridTargets();
    for (std::size_t index = 0; index < targets.size(); ++index)
    {
        auto const swapped = targets.at((index * 4) % targets.size()).target;
        for (auto& sample : targets.at(index).samples)
        {
            sample = featuresFor(swapped);
        }
    }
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
    EyeTrackingCalibrationModelTest, RejectsOutliersBeforeFitting
)
{
    auto targets = makeGridTargets();
    for (auto& target : targets)
    {
        auto outlier = target.samples.front();
        outlier.eyeY -= 0.5;
        target.samples.push_back(outlier);
    }

    EyeTrackingCalibrationDiagnostics diagnostics;
    auto const model = EyeTrackingCalibrationModel::fit(targets, &diagnostics);
    ASSERT_TRUE(model.has_value());
    EXPECT_EQ(diagnostics.maximumRetainedSamples, GAZE_MINIMUM_SAMPLES_PER_TARGET + 1);
    EXPECT_LT(diagnostics.meanCrossValidationError, 0.02);
    expectNear(model.value().predict(featuresFor({0.3F, 0.7F})), {0.3F, 0.7F}, 0.02F);
}

TEST_F(
    EyeTrackingCalibrationModelTest, FitsPredictsAndRoundTripsCalibrationProfile
)
{
    auto targets = makeGridTargets();
    EyeTrackingCalibrationDiagnostics diagnostics;
    auto model = EyeTrackingCalibrationModel::fit(targets, &diagnostics);
    ASSERT_TRUE(model.has_value());

    EXPECT_TRUE(model.value().isValid());
    EXPECT_EQ(diagnostics.failureReason, EyeTrackingCalibrationFailureReason::None);
    EXPECT_EQ(diagnostics.crossValidationTargetsEvaluated, targets.size());
    EXPECT_GT(model.value().confidence(), 0.9F);
    EXPECT_LE(model.value().confidence(), 1.0F);
    EXPECT_EQ(diagnostics.minimumRetainedSamples, GAZE_MINIMUM_SAMPLES_PER_TARGET + 1);

    for (auto const point :
         {cv::Point2f{0.5F, 0.5F}, cv::Point2f{0.3F, 0.2F}, cv::Point2f{0.8F, 0.6F}})
    {
        expectNear(model.value().predict(featuresFor(point)), point, 0.02F);
    }

    EXPECT_FALSE(model.value().save(profilePath().string()));
    model.value().setAnatomy(anatomy());
    ASSERT_TRUE(model.value().save(profilePath().string()));
    EyeTrackingCalibrationModel loaded;
    ASSERT_TRUE(loaded.load(profilePath().string()));
    EXPECT_TRUE(loaded.isValid());
    auto const features = featuresFor({0.3F, 0.2F});
    auto const prediction = model.value().predict(features);
    ASSERT_TRUE(prediction.has_value());
    expectNear(loaded.predict(features), prediction.value(), 1.0e-5F);
}

TEST_F(
    EyeTrackingCalibrationModelTest, CompensatesHeadRotationAndDistance
)
{
    auto const model = EyeTrackingCalibrationModel::fit(makeGridTargets());
    ASSERT_TRUE(model.has_value());

    for (auto const head : {
             HeadState{.yaw = 0.25},
             HeadState{.yaw = -0.2, .pitch = 0.15},
             HeadState{.scale = REFERENCE_SCALE * 1.3},
             HeadState{.pitch = -0.1, .scale = REFERENCE_SCALE * 0.8},
         })
    {
        for (auto const point : {cv::Point2f{0.2F, 0.2F}, cv::Point2f{0.8F, 0.7F}})
        {
            expectNear(model.value().predict(featuresFor(point, head)), point, 0.03F);
        }
    }
}

TEST_F(
    EyeTrackingCalibrationModelTest, LearnsTheEyeGainFromHeadMovementOnATarget
)
{
    constexpr double gainX = 1.4;
    constexpr double gainY = 1.2;
    auto targets = withGain(makeGridTargets(), gainX, gainY);

    auto const withoutMovement = EyeTrackingCalibrationModel::fit(targets);
    ASSERT_TRUE(withoutMovement.has_value());
    EXPECT_NEAR(withoutMovement.value().eyeGain().at(0), 1.0, 0.05);
    EXPECT_NEAR(withoutMovement.value().eyeGain().at(1), 1.0, 0.05);

    addHeadMovement(targets, gainX, gainY);
    auto const model = EyeTrackingCalibrationModel::fit(targets);
    ASSERT_TRUE(model.has_value());
    EXPECT_NEAR(model.value().eyeGain().at(0), gainX, 0.1);
    EXPECT_NEAR(model.value().eyeGain().at(1), gainY, 0.1);

    HeadState const turned{.yaw = 0.2, .pitch = -0.12};
    for (auto const point : {cv::Point2f{0.2F, 0.3F}, cv::Point2f{0.7F, 0.8F}})
    {
        expectNear(model.value().predict(featuresFor(point, turned, gainX, gainY)), point, 0.03F);
    }
}

TEST_F(
    EyeTrackingCalibrationModelTest, LoadsValidTemporaryOrBackupProfiles
)
{
    auto model = fitWithAnatomy();
    ASSERT_TRUE(model.has_value());
    ASSERT_TRUE(model.value().save(profilePath().string()));

    const auto temporaryPath = std::filesystem::path(profilePath().string() + ".tmp");
    const auto backupPath = std::filesystem::path(profilePath().string() + ".bak");
    std::filesystem::copy_file(profilePath(), temporaryPath);
    writeProfile("invalid profile\n");

    EyeTrackingCalibrationModel loadedFromTemporary;
    ASSERT_TRUE(loadedFromTemporary.load(profilePath().string()));
    EXPECT_TRUE(loadedFromTemporary.isValid());

    std::filesystem::remove(temporaryPath);
    ASSERT_TRUE(model.value().save(profilePath().string()));
    std::filesystem::copy_file(profilePath(), backupPath);
    writeProfile("invalid profile\n");
    EyeTrackingCalibrationModel loadedFromBackup;
    EXPECT_TRUE(loadedFromBackup.load(profilePath().string()));
    EXPECT_TRUE(loadedFromBackup.isValid());
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsUnwritableAndMalformedProfiles
)
{
    auto model = fitWithAnatomy();
    ASSERT_TRUE(model.has_value());

    EXPECT_FALSE(model.value().save((profilePath() / "profile.dat").string()));

    writeProfile("UFEEL_GAZE_PROFILE 999 0.1\n");
    EyeTrackingCalibrationModel loaded;
    EXPECT_FALSE(loaded.load(profilePath().string()));
    EXPECT_FALSE(loaded.isValid());
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsMalformedProfileFields
)
{
    const std::string header = "UFEEL_GAZE_PROFILE 8 0.1\n";
    const std::vector<std::string> malformedProfiles{
        "truncated header",
        std::string("INVALID_SIGNATURE 8 0.1\n") + validProfileBody() + validAnatomy(),
        std::string("UFEEL_GAZE_PROFILE 7 0.1\n") + validProfileBody() + validAnatomy(),
        std::string("UFEEL_GAZE_PROFILE 8 -0.1\n") + validProfileBody() + validAnatomy(),
        std::string("UFEEL_GAZE_PROFILE 8 0.5\n") + validProfileBody() + validAnatomy(),
        header + "0 1 1\n0 0 1 1\n0.5 0.1 0 0 0 0\n0.5 0 0.1 0 0 0\n" + validAnatomy(),
        header + "0.1 0 1\n0 0 1 1\n0.5 0.1 0 0 0 0\n0.5 0 0.1 0 0 0\n" + validAnatomy(),
        header + "0.1 1 1\n0 0 0 1\n0.5 0.1 0 0 0 0\n0.5 0 0.1 0 0 0\n" + validAnatomy(),
        header + "0.1 1 1\n0 0 1 1\n0.5 1e7 0 0 0 0\n0.5 0 0.1 0 0 0\n" + validAnatomy(),
        header + "0.1 1 1\n0 0 1 1\n0.5 nan 0 0 0 0\n0.5 0 0.1 0 0 0\n" + validAnatomy(),
        header + "0.1 1 1\n0 0 1 1\n0.5 0.1 0 0 0 0\n0.5 0 0.1\n",
        header + validProfileBody() + validAnatomy() + "extra",
    };

    for (const auto& contents : malformedProfiles)
    {
        writeProfile(contents);
        EyeTrackingCalibrationModel loaded;
        EXPECT_FALSE(loaded.load(profilePath().string())) << contents;
        EXPECT_FALSE(loaded.isValid());
    }

    writeProfile(header + validProfileBody() + validAnatomy());
    EyeTrackingCalibrationModel loaded;
    ASSERT_TRUE(loaded.load(profilePath().string()));
    expectNear(loaded.predict(featuresFor({0.5F, 0.5F})), {0.5F, 0.53F}, 0.001F);
}

TEST_F(
    EyeTrackingCalibrationModelTest, PersistsTheEyeAnatomy
)
{
    auto model = fitWithAnatomy();
    ASSERT_TRUE(model.has_value());
    ASSERT_TRUE(model.value().save(profilePath().string()));

    EyeTrackingCalibrationModel loaded;
    ASSERT_TRUE(loaded.load(profilePath().string()));
    EXPECT_DOUBLE_EQ(loaded.anatomy().eyeballs.at(1).center(0), -0.5);
    EXPECT_DOUBLE_EQ(loaded.anatomy().eyeballs.at(1).radius, 0.17);
    EXPECT_DOUBLE_EQ(loaded.anatomy().restingYaw.at(1), -0.05);

    EXPECT_DOUBLE_EQ(loaded.anatomy().restingPitch, -0.8);

    for (const auto* lines :
         {"",
          "0.5 0.4 -0.1 0.16\n",
          "0.5 0.4 -0.1 0\n-0.5 0.4 -0.1 0.16\n0.07 -0.05 0.01\n",
          "0.5 0.4 1e9 0.16\n-0.5 0.4 -0.1 0.16\n0.07 -0.05 0.01\n",
          "0.5 0.4 -0.1 0.16\n-0.5 0.4 -0.1 0.16\n0.07\n"})
    {
        writeProfile(std::string("UFEEL_GAZE_PROFILE 8 0.1\n") + validProfileBody() + lines);
        EyeTrackingCalibrationModel malformed;
        EXPECT_FALSE(malformed.load(profilePath().string())) << lines;
    }
}

TEST_F(
    EyeTrackingCalibrationModelTest, SaveRejectsFilesystemErrors
)
{
    auto model = fitWithAnatomy();
    ASSERT_TRUE(model.has_value());

    const auto temporaryPath = std::filesystem::path(profilePath().string() + ".tmp");
    std::filesystem::create_directories(temporaryPath / "child");
    EXPECT_FALSE(model.value().save(profilePath().string()));
    std::filesystem::remove_all(temporaryPath);

    ASSERT_TRUE(model.value().save(profilePath().string()));
    const auto backupPath = std::filesystem::path(profilePath().string() + ".bak");
    std::filesystem::create_directories(backupPath / "child");
    EXPECT_FALSE(model.value().save(profilePath().string()));
    std::filesystem::remove_all(backupPath);
}

TEST_F(
    EyeTrackingCalibrationModelTest, RejectsInvalidPredictionAndProfileInputs
)
{
    EyeTrackingCalibrationModel model;
    auto features = featuresFor({0.5F, 0.5F});

    EXPECT_FALSE(model.isValid());
    EXPECT_FLOAT_EQ(model.confidence(), 0.0F);
    EXPECT_FALSE(model.predict(features));
    EXPECT_FALSE(model.save(""));
    EXPECT_FALSE(model.save(profilePath().string()));
    EXPECT_FALSE(model.load(""));
    EXPECT_FALSE(model.load(profilePath().string()));

    auto fitted = fitWithAnatomy();
    ASSERT_TRUE(fitted.has_value());

    features.eyeX = std::numeric_limits<double>::infinity();
    EXPECT_FALSE(fitted.value().predict(features));
    features = featuresFor({0.5F, 0.5F});
    features.scale = 0.0;
    EXPECT_FALSE(fitted.value().predict(features));
    features = featuresFor({0.5F, 0.5F});
    features.eyeX = 2.0;
    EXPECT_FALSE(fitted.value().predict(features));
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
