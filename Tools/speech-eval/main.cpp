#include "SpeechToText/SpeechRecognizer.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "nlohmann/json.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{

constexpr std::size_t kChunkSamples = 1600;
constexpr std::size_t kTrailingSilenceSamples = 16000;
constexpr double kSampleRate = 16000.0;

struct Options
{
    std::string model;
    std::vector<std::string> phrases;
    std::vector<std::string> clips;
    SpeechEndpointer endpointer;
    bool partials = false;
};

auto readLines(
    const std::string& path
) -> std::vector<std::string>
{
    std::ifstream file(path);
    if (!file)
    {
        throw std::runtime_error("Cannot read " + path);
    }

    std::vector<std::string> lines;
    for (std::string line; std::getline(file, line);)
    {
        if (!line.empty() && line.front() != '#')
        {
            lines.push_back(line);
        }
    }
    return lines;
}

auto readWav(
    const std::string& path
) -> std::vector<int16_t>
{
    std::ifstream file(path, std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(file), {}};
    auto readUint = [&bytes](std::size_t offset, std::size_t size) -> std::uint32_t {
        std::uint32_t value = 0;
        std::memcpy(&value, bytes.data() + offset, size);
        return value;
    };
    auto tagAt = [&bytes](std::size_t offset) -> std::string_view {
        return {bytes.data() + offset, 4};
    };

    if (bytes.size() < 12 || tagAt(0) != "RIFF" || tagAt(8) != "WAVE")
    {
        throw std::runtime_error("Not a WAV file: " + path);
    }

    bool supported = false;
    for (std::size_t offset = 12; offset + 8 <= bytes.size();)
    {
        const std::string_view tag = tagAt(offset);
        const std::size_t size = readUint(offset + 4, 4);
        const std::size_t body = offset + 8;
        if (body + size > bytes.size())
        {
            break;
        }
        if (tag == "fmt " && size >= 16)
        {
            supported = readUint(body, 2) == 1 && readUint(body + 2, 2) == 1 &&
                        readUint(body + 4, 4) == static_cast<std::uint32_t>(kSampleRate) &&
                        readUint(body + 14, 2) == 16;
        }
        else if (tag == "data" && supported)
        {
            std::vector<int16_t> samples(size / sizeof(int16_t));
            std::memcpy(samples.data(), bytes.data() + body, samples.size() * sizeof(int16_t));
            return samples;
        }
        offset = body + size + (size % 2);
    }

    throw std::runtime_error("Expected 16 kHz mono 16-bit PCM WAV: " + path);
}

auto parseOptions(
    std::span<char*> arguments
) -> Options
{
    Options options;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string_view argument = arguments[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= arguments.size())
            {
                throw std::invalid_argument(std::string(argument) + " needs a value");
            }
            return arguments[++i];
        };

        if (argument == "--model")
        {
            options.model = value();
        }
        else if (argument == "--phrases")
        {
            options.phrases = readLines(value());
        }
        else if (argument == "--mode")
        {
            options.endpointer.mode = std::stoi(value());
        }
        else if (argument == "--end-silence")
        {
            options.endpointer.endSilenceSeconds = std::stof(value());
        }
        else if (argument == "--partials")
        {
            options.partials = true;
        }
        else
        {
            options.clips.emplace_back(argument);
        }
    }

    if (options.model.empty() || options.clips.empty())
    {
        throw std::invalid_argument(
            "Usage: ufeel_speech_eval --model DIR [--phrases FILE] [--mode 0-3] "
            "[--end-silence SECONDS] [--partials] CLIP.wav..."
        );
    }
    return options;
}

auto toJson(
    const std::string& clip, double seconds, double clipStart, const RecognitionResult& result
) -> nlohmann::json
{
    nlohmann::json words = nlohmann::json::array();
    for (const RecognizedWord& word : result.words)
    {
        words.push_back({
            {"word", word.text},
            {"conf", word.confidence},
            {"start", word.startSeconds - clipStart},
            {"end", word.endSeconds - clipStart},
        });
    }

    return {
        {"clip", clip},
        {"time", seconds},
        {"final", result.isFinal},
        {"text", result.text},
        {"words", words},
    };
}

void evaluate(
    SpeechRecognizer& recognizer, const std::string& clip, bool partials, std::size_t& streamSamples
)
{
    std::vector<int16_t> samples = readWav(clip);
    samples.resize(samples.size() + kTrailingSilenceSamples, 0);
    recognizer.reset();
    const double clipStart = static_cast<double>(streamSamples) / kSampleRate;
    streamSamples += samples.size();

    std::string lastPartial;
    std::size_t fed = 0;
    auto report = [&](const RecognitionResult& result) {
        const double seconds = static_cast<double>(fed) / kSampleRate;
        if (result.isFinal ? result.words.empty() : (!partials || result.text == lastPartial))
        {
            return;
        }
        lastPartial = result.isFinal ? std::string() : result.text;
        std::cout << toJson(clip, seconds, clipStart, result).dump() << '\n';
    };

    for (std::size_t offset = 0; offset < samples.size(); offset += kChunkSamples)
    {
        const std::size_t count = std::min(kChunkSamples, samples.size() - offset);
        fed += count;
        report(recognizer.recognize(samples.data() + offset, count));
    }
    report(recognizer.flush());
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        const Options options =
            parseOptions(std::span(argv, static_cast<std::size_t>(argc)).subspan(1));
        SpeechRecognizer recognizer(options.model);
        recognizer.setEndpointer(options.endpointer);
        if (!options.phrases.empty() && !recognizer.setVocabulary(options.phrases))
        {
            throw std::invalid_argument("No phrase uses only words of the speech model");
        }

        std::size_t streamSamples = 0;
        for (const std::string& clip : options.clips)
        {
            evaluate(recognizer, clip, options.partials, streamSamples);
        }
        return 0;
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }
}
