#include "Emotions/EmotionModelSpec.hpp"

#include "Emotions/EmotionResult.hpp"
#include "Utils/Utf8Path.hpp"
#include "nlohmann/json.hpp"
#include "nlohmann/json_fwd.hpp"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{

constexpr std::string_view kSpecFormat = "emotion-onnx/1";
constexpr std::size_t kInputRank = 4;
constexpr int kInputChannels = 3;

auto parseAffectWeight(
    const nlohmann::json& json
) -> Affect
{
    const auto weight = json.get<std::vector<float>>();
    if (weight.size() != 2 || !std::ranges::all_of(weight, [](float value) -> bool {
            return value >= -1.0F && value <= 1.0F;
        }))
    {
        throw std::runtime_error("affect weights must be [valence, arousal] between -1 and 1");
    }
    return {.valence = weight.front(), .arousal = weight.back()};
}

void parseAffect(
    const nlohmann::json& json, EmotionModelSpec& spec
)
{
    const bool hasOutput = json.contains("name");
    const bool hasWeights = json.contains("weights");
    if (!hasOutput && !hasWeights)
    {
        throw std::runtime_error("affect needs an output name or weights");
    }
    if (hasOutput)
    {
        spec.affectOutput = json.at("name").get<std::string>();
        if (spec.affectOutput.empty() || json.at("shape") != nlohmann::json({1, 2}) ||
            json.at("order") != nlohmann::json({"valence", "arousal"}) ||
            json.at("range") != nlohmann::json({-1, 1}))
        {
            throw std::runtime_error(
                "affect output must be a named [1, 2] output, [valence, arousal] between -1 and 1"
            );
        }
    }
    if (hasWeights)
    {
        for (const auto& name : spec.classes)
        {
            spec.affectWeights.push_back(parseAffectWeight(json.at("weights").at(name)));
        }
    }
}

auto parseSpec(
    const nlohmann::json& json, const std::filesystem::path& directory
) -> EmotionModelSpec
{
    if (json.at("format").get<std::string>() != kSpecFormat)
    {
        throw std::runtime_error("unsupported format, expected " + std::string(kSpecFormat));
    }

    const auto& shape = json.at("input").at("shape");
    if (shape.size() != kInputRank || shape.at(1).get<int>() != kInputChannels ||
        shape.at(2).get<int>() != shape.at(3).get<int>() || shape.at(2).get<int>() <= 0)
    {
        throw std::runtime_error("input shape must be [1, 3, S, S]");
    }

    const auto& crop = json.at("face_crop");
    const auto& tracker = json.at("tracker");
    EmotionModelSpec spec{
        .modelPath = directory / json.at("model").get<std::string>(),
        .modelId = json.value("model_id", std::string()),
        .classes = json.at("classes").get<std::vector<std::string>>(),
        .inputSize = shape.at(2).get<int>(),
        .probabilitiesOutput = json.at("output").at("name").get<std::string>(),
        .features = std::nullopt,
        .affectOutput = {},
        .affectWeights = {},
        .faceDetector =
            {
                .modelPath = directory / crop.at("detector").get<std::string>(),
                .scoreThreshold = crop.at("detector_score").get<float>(),
                .maxSide = crop.at("detector_max_side").get<int>(),
            },
        .faceCrop =
            {
                .scale = crop.at("scale").get<float>(),
                .shiftY = crop.at("shift_y").get<float>(),
                .alignEyes = crop.at("align_eyes").get<bool>(),
            },
        .thresholds = {},
        .tracker =
            {
                .smoothingSeconds = tracker.at("smoothing_seconds").get<double>(),
                .releaseRatio = tracker.at("release_ratio").get<double>(),
                .faceTimeoutSeconds = tracker.at("face_timeout_seconds").get<double>(),
            },
    };

    if (spec.classes.empty())
    {
        throw std::runtime_error("no classes");
    }
    if (spec.probabilitiesOutput.empty())
    {
        throw std::runtime_error("output needs a name");
    }
    if (json.contains("features"))
    {
        const auto& features = json.at("features");
        spec.features = EmotionFeatureOutput{
            .name = features.at("name").get<std::string>(),
            .size = features.at("size").get<std::size_t>(),
        };
        if (spec.features->name.empty() || spec.features->size == 0)
        {
            throw std::runtime_error("features need a name and a size");
        }
    }
    if (json.contains("affect"))
    {
        parseAffect(json.at("affect"), spec);
    }
    for (const auto& name : spec.classes)
    {
        spec.thresholds.push_back(json.at("thresholds").at(name).get<float>());
    }
    return spec;
}

} // namespace

auto loadEmotionModelSpec(
    const std::filesystem::path& path
) -> EmotionModelSpec
{
    std::ifstream file(path);
    if (!file)
    {
        throw std::runtime_error("Unable to open emotion model spec: " + utf8FromPath(path));
    }

    try
    {
        return parseSpec(nlohmann::json::parse(file), path.parent_path());
    }
    catch (const nlohmann::json::exception& error)
    {
        throw std::runtime_error(
            "Invalid emotion model spec " + utf8FromPath(path) + ": " + error.what()
        );
    }
    catch (const std::runtime_error& error)
    {
        throw std::runtime_error(
            "Invalid emotion model spec " + utf8FromPath(path) + ": " + error.what()
        );
    }
}

auto supportsEmotionCalibration(
    const EmotionModelSpec& spec
) -> bool
{
    return spec.features.has_value() && !spec.modelId.empty();
}
