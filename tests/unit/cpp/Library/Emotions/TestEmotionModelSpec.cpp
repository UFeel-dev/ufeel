#include "Emotions/EmotionModelSpec.hpp"
#include "Emotions/EmotionResult.hpp"
#include "Library/Emotions/EmotionTestPaths.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace
{

class TemporaryDirectory
{
public:

    TemporaryDirectory()
        : path_(
              std::filesystem::temp_directory_path() /
              (std::string("ufeel-emotion-spec-") +
               ::testing::UnitTest::GetInstance()->current_test_info()->name() + "-" +
               std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))
          )
    {
        std::filesystem::create_directories(path_);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory(TemporaryDirectory&&) = delete;
    auto operator=(const TemporaryDirectory&) -> TemporaryDirectory& = delete;
    auto operator=(TemporaryDirectory&&) -> TemporaryDirectory& = delete;

    ~TemporaryDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    [[nodiscard]] auto write(
        const std::string& content
    ) const -> std::filesystem::path
    {
        const auto file = path_ / "spec.json";
        std::ofstream(file) << content;
        return file;
    }

    [[nodiscard]] auto path() const -> const std::filesystem::path&
    {
        return path_;
    }

private:

    std::filesystem::path path_;
};

auto specJson(
    const std::string& format,
    const std::string& thresholds,
    const std::string& extra = {},
    const std::string& output = R"("output": {"name": "scores"},)"
) -> std::string
{
    return R"({"format": ")" + format +
           R"(", "model": "model.onnx", "classes": ["happy", "sad"],)" + output + extra + R"(
        "input": {"shape": [1, 3, 64, 64]},
        "face_crop": {"detector": "yunet.onnx", "detector_score": 0.7, "detector_max_side": 320,
                      "scale": 1.1, "shift_y": 0.05, "align_eyes": false},
        "thresholds": )" +
           thresholds + R"(,
        "tracker": {"smoothing_seconds": 0.3, "release_ratio": 0.75, "face_timeout_seconds": 2.0}})";
}

} // namespace

TEST(
    EmotionModelSpecTest, ReadsEveryDeploymentParameter
)
{
    const TemporaryDirectory directory;
    const auto spec = loadEmotionModelSpec(
        directory.write(specJson("emotion-onnx/1", R"({"sad": 0.4, "happy": 0.6})"))
    );

    EXPECT_EQ(spec.modelPath, directory.path() / "model.onnx");
    EXPECT_EQ(spec.classes, (std::vector<std::string>{"happy", "sad"}));
    EXPECT_EQ(spec.thresholds, (std::vector<float>{0.6F, 0.4F}));
    EXPECT_EQ(spec.inputSize, 64);
    EXPECT_EQ(spec.faceDetector.modelPath, directory.path() / "yunet.onnx");
    EXPECT_FLOAT_EQ(spec.faceDetector.scoreThreshold, 0.7F);
    EXPECT_EQ(spec.faceDetector.maxSide, 320);
    EXPECT_FLOAT_EQ(spec.faceCrop.scale, 1.1F);
    EXPECT_FLOAT_EQ(spec.faceCrop.shiftY, 0.05F);
    EXPECT_FALSE(spec.faceCrop.alignEyes);
    EXPECT_DOUBLE_EQ(spec.tracker.smoothingSeconds, 0.3);
    EXPECT_DOUBLE_EQ(spec.tracker.releaseRatio, 0.75);
    EXPECT_DOUBLE_EQ(spec.tracker.faceTimeoutSeconds, 2.0);
    EXPECT_EQ(spec.probabilitiesOutput, "scores");
    EXPECT_FALSE(spec.features.has_value());
    EXPECT_FALSE(supportsEmotionCalibration(spec));
}

TEST(
    EmotionModelSpecTest, ReadsTheFeatureOutputAndModelIdNeededForEmotionCalibration
)
{
    const TemporaryDirectory directory;
    const auto spec = loadEmotionModelSpec(directory.write(specJson(
        "emotion-onnx/1",
        R"({"sad": 0.4, "happy": 0.6})",
        R"("features": {"name": "embedding", "size": 32}, "model_id": "abc123",)"
    )));

    ASSERT_TRUE(spec.features.has_value());
    EXPECT_EQ(spec.features.value().name, "embedding");
    EXPECT_EQ(spec.features.value().size, 32U);
    EXPECT_EQ(spec.modelId, "abc123");
    EXPECT_TRUE(supportsEmotionCalibration(spec));
}

TEST(
    EmotionModelSpecTest, NeedsAModelIdToCalibrateEmotions
)
{
    const TemporaryDirectory directory;
    const auto spec = loadEmotionModelSpec(directory.write(specJson(
        "emotion-onnx/1",
        R"({"sad": 0.4, "happy": 0.6})",
        R"("features": {"name": "embedding", "size": 32},)"
    )));

    EXPECT_FALSE(supportsEmotionCalibration(spec));
}

TEST(
    EmotionModelSpecTest, RejectsFeaturesWithoutASize
)
{
    const TemporaryDirectory directory;

    EXPECT_THROW(
        static_cast<void>(loadEmotionModelSpec(directory.write(specJson(
            "emotion-onnx/1",
            R"({"sad": 0.4, "happy": 0.6})",
            R"("features": {"name": "embedding", "size": 0},)"
        )))),
        std::runtime_error
    );
}

TEST(
    EmotionModelSpecTest, ReadsTheAffectOutputAndWeights
)
{
    const TemporaryDirectory directory;
    const auto load = [&directory](const std::string& affect) -> EmotionModelSpec {
        return loadEmotionModelSpec(
            directory.write(specJson("emotion-onnx/1", R"({"sad": 0.4, "happy": 0.6})", affect))
        );
    };

    const auto none = load({});
    EXPECT_TRUE(none.affectOutput.empty());
    EXPECT_TRUE(none.affectWeights.empty());

    const auto output = load(
        R"("affect": {"name": "affect", "shape": [1, 2], "order": ["valence", "arousal"], "range": [-1, 1]},)"
    );
    EXPECT_EQ(output.affectOutput, "affect");
    EXPECT_TRUE(output.affectWeights.empty());

    const auto weights =
        load(R"("affect": {"weights": {"sad": [-0.5, -0.3], "happy": [0.8, 0.1]}},)");
    EXPECT_TRUE(weights.affectOutput.empty());
    EXPECT_EQ(
        weights.affectWeights,
        (std::vector<Affect>{
            {.valence = 0.8F, .arousal = 0.1F},
            {.valence = -0.5F, .arousal = -0.3F},
        })
    );
}

TEST(
    EmotionModelSpecTest, RejectsAnInvalidAffect
)
{
    const TemporaryDirectory directory;

    for (const std::string affect : {
             R"({})",
             R"({"name": "", "shape": [1, 2], "order": ["valence", "arousal"], "range": [-1, 1]})",
             R"({"name": "a", "shape": [1, 3], "order": ["valence", "arousal"], "range": [-1, 1]})",
             R"({"name": "a", "shape": [1, 2], "order": ["arousal", "valence"], "range": [-1, 1]})",
             R"({"name": "a", "shape": [1, 2], "order": ["valence", "arousal"], "range": [0, 1]})",
             R"({"weights": {"happy": [0.8, 0.1]}})",
             R"({"weights": {"happy": [0.8], "sad": [-0.5, -0.3]}})",
             R"({"weights": {"happy": [1.8, 0.1], "sad": [-0.5, -0.3]}})",
         })
    {
        EXPECT_THROW(
            static_cast<void>(loadEmotionModelSpec(directory.write(specJson(
                "emotion-onnx/1", R"({"sad": 0.4, "happy": 0.6})", R"("affect": )" + affect + ","
            )))),
            std::runtime_error
        ) << affect;
    }
}

TEST(
    EmotionModelSpecTest, RejectsSpecsWithoutANamedProbabilityOutput
)
{
    const TemporaryDirectory directory;

    for (const std::string output : {"", R"("output": {"name": ""},)"})
    {
        EXPECT_THROW(
            static_cast<void>(loadEmotionModelSpec(directory.write(
                specJson("emotion-onnx/1", R"({"sad": 0.4, "happy": 0.6})", {}, output)
            ))),
            std::runtime_error
        );
    }
}

TEST(
    EmotionModelSpecTest, RejectsMissingFilesFormatsAndThresholds
)
{
    const TemporaryDirectory directory;

    EXPECT_THROW(
        static_cast<void>(loadEmotionModelSpec(directory.path() / "missing.json")),
        std::runtime_error
    );
    EXPECT_THROW(
        static_cast<void>(loadEmotionModelSpec(
            directory.write(specJson("emotion-onnx/0", R"({"sad": 0.4, "happy": 0.6})"))
        )),
        std::runtime_error
    );
    EXPECT_THROW(
        static_cast<void>(
            loadEmotionModelSpec(directory.write(specJson("emotion-onnx/1", R"({"happy": 0.6})")))
        ),
        std::runtime_error
    );
}

TEST(
    EmotionModelSpecTest, BundledSpecPointsToExistingModels
)
{
    const auto spec = loadEmotionModelSpec(emotionModelSpecPath());

    EXPECT_TRUE(std::filesystem::exists(spec.modelPath));
    EXPECT_TRUE(std::filesystem::exists(spec.faceDetector.modelPath));
    EXPECT_EQ(spec.thresholds.size(), spec.classes.size());
    EXPECT_TRUE(supportsEmotionCalibration(spec));
}
