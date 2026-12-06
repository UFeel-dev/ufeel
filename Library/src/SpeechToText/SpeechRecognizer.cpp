#include "SpeechToText/SpeechRecognizer.hpp"

#include "Utils/Utf8Path.hpp"
#include "vosk_api.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr const char* kUnknownWord = "[unk]";

} // namespace

SpeechRecognizer::SpeechRecognizer(
    const std::string& modelPath
)
{
    model_ = vosk_model_new(narrowPath(pathFromUtf8(modelPath)).c_str());

    if (model_ == nullptr)
    {
        throw std::runtime_error("Failed to load Vosk model.");
    }

    recognizer_ = createRecognizer(sampleRate_, grammar_);

    if (recognizer_ == nullptr)
    {
        vosk_model_free(model_);
        model_ = nullptr;

        throw std::runtime_error("Failed to create Vosk recognizer.");
    }
}

SpeechRecognizer::~SpeechRecognizer()
{
    if (recognizer_ != nullptr)
    {
        vosk_recognizer_free(recognizer_);
        recognizer_ = nullptr;
    }

    if (model_ != nullptr)
    {
        vosk_model_free(model_);
        model_ = nullptr;
    }
}

auto SpeechRecognizer::process(
    const int16_t* samples, std::size_t sampleCount
) -> std::string
{
    const int bytes = static_cast<int>(sampleCount * sizeof(int16_t));

    const int accepted =
        vosk_recognizer_accept_waveform(recognizer_, reinterpret_cast<const char*>(samples), bytes);

    if (accepted != 0)
    {
        return removeUnknownWords(extractFinalText(vosk_recognizer_result(recognizer_)));
    }

    return removeUnknownWords(extractPartialText(vosk_recognizer_partial_result(recognizer_)));
}

auto SpeechRecognizer::finalize() -> std::string
{
    return removeUnknownWords(extractFinalText(vosk_recognizer_final_result(recognizer_)));
}

void SpeechRecognizer::reset()
{
    vosk_recognizer_reset(recognizer_);
}

auto SpeechRecognizer::setSampleRate(
    double sampleRate
) -> bool
{
    if (sampleRate == sampleRate_)
    {
        return true;
    }

    VoskRecognizer* recognizer = createRecognizer(sampleRate, grammar_);

    if (recognizer == nullptr)
    {
        return false;
    }

    vosk_recognizer_free(recognizer_);
    recognizer_ = recognizer;
    sampleRate_ = sampleRate;

    return true;
}

auto SpeechRecognizer::setVocabulary(
    const std::vector<std::string>& phrases
) -> bool
{
    std::string grammar;
    if (!phrases.empty())
    {
        const auto known = knownPhrases(phrases);
        if (known.empty())
        {
            return false;
        }
        grammar = grammarJson(known);
    }

    VoskRecognizer* recognizer = createRecognizer(sampleRate_, grammar);

    if (recognizer == nullptr)
    {
        return false;
    }

    vosk_recognizer_free(recognizer_);
    recognizer_ = recognizer;
    grammar_ = grammar;

    return true;
}

auto SpeechRecognizer::grammarJson(
    const std::vector<std::string>& phrases
) -> std::string
{
    std::ostringstream json;
    json << '[';
    for (const auto& phrase : phrases)
    {
        json << '"';
        for (const char character : phrase)
        {
            if (character == '"' || character == '\\')
            {
                json << '\\';
            }
            json << character;
        }
        json << "\",";
    }
    json << '"' << kUnknownWord << "\"]";
    return json.str();
}

auto SpeechRecognizer::knownPhrases(
    const std::vector<std::string>& phrases
) const -> std::vector<std::string>
{
    std::vector<std::string> known;
    for (const auto& phrase : phrases)
    {
        std::string normalized;
        bool recognizable = true;
        std::istringstream words(phrase);
        std::string word;
        while (words >> word)
        {
            for (char& character : word)
            {
                character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
            }
            if (vosk_model_find_word(model_, word.c_str()) < 0)
            {
                recognizable = false;
                break;
            }
            normalized += normalized.empty() ? word : ' ' + word;
        }
        if (recognizable && !normalized.empty())
        {
            known.push_back(std::move(normalized));
        }
    }
    return known;
}

auto SpeechRecognizer::createRecognizer(
    double sampleRate, const std::string& grammar
) const -> VoskRecognizer*
{
    const auto rate = static_cast<float>(sampleRate);
    return grammar.empty() ? vosk_recognizer_new(model_, rate)
                           : vosk_recognizer_new_grm(model_, rate, grammar.c_str());
}

auto SpeechRecognizer::removeUnknownWords(
    const std::string& text
) -> std::string
{
    const std::string unknown(kUnknownWord);
    std::string kept;
    std::istringstream words(text);
    std::string word;
    while (words >> word)
    {
        if (word == unknown)
        {
            continue;
        }
        if (!kept.empty())
        {
            kept += ' ';
        }
        kept += word;
    }
    return kept;
}

auto SpeechRecognizer::extractText(
    const char* json, const char* key
) -> std::string
{
    if (json == nullptr)
    {
        return {};
    }

    const std::string value(json);
    const std::string search = std::string("\"") + key + "\"";

    const std::size_t keyPosition = value.find(search);

    if (keyPosition == std::string::npos)
    {
        return {};
    }

    const std::size_t start = value.find('"', keyPosition + search.size());

    if (start == std::string::npos)
    {
        return {};
    }

    const std::size_t end = value.find('"', start + 1);

    if (end == std::string::npos)
    {
        return {};
    }

    return value.substr(start + 1, end - start - 1);
}

auto SpeechRecognizer::extractFinalText(
    const char* json
) -> std::string
{
    return extractText(json, "text");
}

auto SpeechRecognizer::extractPartialText(
    const char* json
) -> std::string
{
    return extractText(json, "partial");
}
