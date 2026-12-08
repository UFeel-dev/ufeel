#include "Emotions/EmotionCalibrationModel.hpp"
#include "opencv2/core.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <ios>
#include <numeric>
#include <string>
#include <system_error>
#include <vector>

namespace
{

constexpr std::size_t kFeatureSize = 16;
auto classes() -> std::vector<std::string>
{
    return {"angry", "happy", "sad"};
}

auto randomVector(
    cv::RNG& random, double scale
) -> std::vector<float>
{
    std::vector<float> values(kFeatureSize);
    for (auto& value : values)
    {
        value = static_cast<float>(random.gaussian(scale));
    }
    return values;
}

auto clusteredTargets(
    cv::RNG& random,
    std::vector<std::vector<float>>& centers,
    std::size_t samplesPerTarget = 30,
    double noise = 0.3
) -> std::vector<EmotionCalibrationTarget>
{
    std::vector<EmotionCalibrationTarget> targets;
    centers.clear();
    for (const auto& emotion : classes())
    {
        centers.push_back(randomVector(random, 1.0));
        EmotionCalibrationTarget target{.emotion = emotion, .samples = {}};
        for (std::size_t index = 0; index < samplesPerTarget; ++index)
        {
            auto sample = randomVector(random, noise);
            std::ranges::transform(sample, centers.back(), sample.begin(), std::plus<>());
            target.samples.push_back(sample);
        }
        targets.push_back(target);
    }
    return targets;
}

auto argmax(
    const std::vector<float>& values
) -> std::size_t
{
    return static_cast<std::size_t>(std::ranges::max_element(values) - values.begin());
}

class EmotionCalibrationModelTest : public ::testing::Test
{
protected:

    void TearDown() override
    {
        std::error_code error;
        std::filesystem::remove_all(directory_, error);
    }

    [[nodiscard]] auto profilePath() const -> std::string
    {
        std::filesystem::create_directories(directory_);
        return (directory_ / "emotion-profile.txt").string();
    }

    [[nodiscard]] auto fitted() -> EmotionCalibrationModel
    {
        auto model = EmotionCalibrationModel::fit(
            classes(), clusteredTargets(random_, centers_), kFeatureSize, "model-a"
        );
        EXPECT_TRUE(model.has_value());
        return model.value();
    }

    cv::RNG random_{7};
    std::vector<std::vector<float>> centers_;

private:

    std::filesystem::path directory_ =
        std::filesystem::temp_directory_path() /
        (std::string("ufeel-emotion-calibration-") +
         ::testing::UnitTest::GetInstance()->current_test_info()->name() + "-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
};

} // namespace

TEST_F(
    EmotionCalibrationModelTest, RecognizesNewSamplesOfEachRecordedEmotion
)
{
    EmotionCalibrationDiagnostics diagnostics;
    const auto model = EmotionCalibrationModel::fit(
        classes(), clusteredTargets(random_, centers_), kFeatureSize, "model-a", &diagnostics
    );

    ASSERT_TRUE(model.has_value());
    EXPECT_TRUE(model.value().isValid());
    EXPECT_FLOAT_EQ(model.value().activationThreshold(), 0.4F);
    for (std::size_t label = 0; label < classes().size(); ++label)
    {
        auto fresh = randomVector(random_, 0.3);
        std::ranges::transform(fresh, centers_.at(label), fresh.begin(), std::plus<>());
        const auto probabilities = model.value().probabilities(fresh);

        ASSERT_EQ(probabilities.size(), classes().size());
        EXPECT_EQ(argmax(probabilities), label);
        EXPECT_NEAR(std::accumulate(probabilities.begin(), probabilities.end(), 0.0F), 1.0F, 1e-5);
    }
    EXPECT_EQ(diagnostics.failureReason, EmotionCalibrationFailureReason::None);
    EXPECT_EQ(diagnostics.targetCount, classes().size());
    EXPECT_EQ(diagnostics.targetsWithEnoughSamples, classes().size());
    EXPECT_EQ(diagnostics.minimumSamples, 30U);
    EXPECT_GT(diagnostics.meanAccuracy, 0.9);
    ASSERT_TRUE(diagnostics.weakestTarget.has_value());
    EXPECT_LT(diagnostics.weakestTarget.value(), classes().size());
}

TEST_F(
    EmotionCalibrationModelTest, IgnoresTheScaleOfTheFeatures
)
{
    auto targets = clusteredTargets(random_, centers_);
    auto scaled = targets;
    for (auto& target : scaled)
    {
        for (auto& sample : target.samples)
        {
            std::ranges::transform(sample, sample.begin(), [](float value) -> float {
                return value * 50.0F;
            });
        }
    }

    const auto model = EmotionCalibrationModel::fit(classes(), targets, kFeatureSize, "model-a");
    const auto scaledModel =
        EmotionCalibrationModel::fit(classes(), scaled, kFeatureSize, "model-a");

    ASSERT_TRUE(model.has_value());
    ASSERT_TRUE(scaledModel.has_value());
    const auto probabilities = model.value().probabilities(centers_.front());
    const auto scaledProbabilities = scaledModel.value().probabilities(centers_.front());
    for (std::size_t label = 0; label < classes().size(); ++label)
    {
        EXPECT_NEAR(probabilities.at(label), scaledProbabilities.at(label), 1e-4);
    }
}

TEST_F(
    EmotionCalibrationModelTest, NeedsEveryEmotionWithEnoughSamples
)
{
    auto targets = clusteredTargets(random_, centers_);
    EmotionCalibrationDiagnostics diagnostics;

    auto missing = targets;
    missing.pop_back();
    EXPECT_FALSE(
        EmotionCalibrationModel::fit(classes(), missing, kFeatureSize, "model-a", &diagnostics)
    );
    EXPECT_EQ(diagnostics.failureReason, EmotionCalibrationFailureReason::MissingEmotions);

    auto tooShort = targets;
    tooShort.back().samples.resize(EMOTION_CALIBRATION_MINIMUM_SAMPLES_PER_TARGET - 1);
    EXPECT_FALSE(
        EmotionCalibrationModel::fit(classes(), tooShort, kFeatureSize, "model-a", &diagnostics)
    );
    EXPECT_EQ(diagnostics.failureReason, EmotionCalibrationFailureReason::InsufficientSamples);
    EXPECT_EQ(diagnostics.minimumSamples, EMOTION_CALIBRATION_MINIMUM_SAMPLES_PER_TARGET - 1);
    EXPECT_EQ(diagnostics.targetsWithEnoughSamples, classes().size() - 1);
}

TEST_F(
    EmotionCalibrationModelTest, KeepsOnlyTheFirstSamplesOfLongRecordingsAndIgnoresMalformedOnes
)
{
    auto targets = clusteredTargets(random_, centers_, 100);
    targets.front().samples.insert(targets.front().samples.begin(), std::vector<float>(3, 1.0F));
    EmotionCalibrationDiagnostics diagnostics;

    EXPECT_TRUE(
        EmotionCalibrationModel::fit(classes(), targets, kFeatureSize, "model-a", &diagnostics)
    );
    EXPECT_EQ(diagnostics.minimumSamples, EMOTION_CALIBRATION_MAXIMUM_SAMPLES_PER_TARGET);
    EXPECT_EQ(diagnostics.maximumSamples, EMOTION_CALIBRATION_MAXIMUM_SAMPLES_PER_TARGET);
}

TEST_F(
    EmotionCalibrationModelTest, RejectsExpressionsItCannotTellApart
)
{
    std::vector<EmotionCalibrationTarget> targets;
    for (const auto& emotion : classes())
    {
        EmotionCalibrationTarget target{.emotion = emotion, .samples = {}};
        for (int index = 0; index < 30; ++index)
        {
            target.samples.push_back(randomVector(random_, 1.0));
        }
        targets.push_back(target);
    }
    EmotionCalibrationDiagnostics diagnostics;

    EXPECT_FALSE(
        EmotionCalibrationModel::fit(classes(), targets, kFeatureSize, "model-a", &diagnostics)
    );
    EXPECT_EQ(diagnostics.failureReason, EmotionCalibrationFailureReason::IndistinctExpressions);
    EXPECT_LT(diagnostics.meanAccuracy, 0.5);
}

TEST_F(
    EmotionCalibrationModelTest, NeedsAModelThatExportsIdentifiedFeatures
)
{
    EmotionCalibrationDiagnostics diagnostics;

    EXPECT_FALSE(
        EmotionCalibrationModel::fit(
            classes(), clusteredTargets(random_, centers_), kFeatureSize, "", &diagnostics
        )
    );
    EXPECT_EQ(diagnostics.failureReason, EmotionCalibrationFailureReason::UnsupportedModel);
}

TEST_F(
    EmotionCalibrationModelTest, RoundTripsProfilesOfTheSameModel
)
{
    const auto model = fitted();
    ASSERT_TRUE(model.save(profilePath()));

    EmotionCalibrationModel loaded;
    ASSERT_TRUE(loaded.load(profilePath(), classes(), kFeatureSize, "model-a"));

    const auto expected = model.probabilities(centers_.back());
    const auto actual = loaded.probabilities(centers_.back());
    for (std::size_t label = 0; label < classes().size(); ++label)
    {
        EXPECT_NEAR(actual.at(label), expected.at(label), 1e-5);
    }
    EXPECT_FLOAT_EQ(loaded.activationThreshold(), model.activationThreshold());
}

TEST_F(
    EmotionCalibrationModelTest, RejectsProfilesOfAnotherModel
)
{
    ASSERT_TRUE(fitted().save(profilePath()));
    EmotionCalibrationModel loaded;

    EXPECT_FALSE(loaded.load(profilePath(), classes(), kFeatureSize, "model-b"));
    EXPECT_FALSE(loaded.load(profilePath(), classes(), kFeatureSize + 1, "model-a"));
    EXPECT_FALSE(
        loaded.load(profilePath(), {"angry", "happy", "surprised"}, kFeatureSize, "model-a")
    );
    EXPECT_FALSE(loaded.isValid());
}

TEST_F(
    EmotionCalibrationModelTest, RejectsCorruptedProfilesAndUnfittedModels
)
{
    ASSERT_TRUE(fitted().save(profilePath()));
    std::ofstream(profilePath(), std::ios::app) << "trailing data\n";
    EmotionCalibrationModel loaded;

    EXPECT_FALSE(loaded.load(profilePath(), classes(), kFeatureSize, "model-a"));
    EXPECT_FALSE(EmotionCalibrationModel().save(profilePath()));
}

TEST(
    EmotionCalibrationFailureReasonTest, DescribesEveryReason
)
{
    for (const auto reason :
         {EmotionCalibrationFailureReason::None,
          EmotionCalibrationFailureReason::NotCalibrating,
          EmotionCalibrationFailureReason::UnsupportedModel,
          EmotionCalibrationFailureReason::MissingEmotions,
          EmotionCalibrationFailureReason::InsufficientSamples,
          EmotionCalibrationFailureReason::SolveFailed,
          EmotionCalibrationFailureReason::IndistinctExpressions})
    {
        EXPECT_FALSE(std::string(emotionCalibrationFailureReasonToString(reason)).empty());
    }
    EXPECT_STREQ(
        emotionCalibrationFailureReasonToString(static_cast<EmotionCalibrationFailureReason>(255)),
        "Unknown emotion calibration failure"
    );
}
