#include "SpeechToText/SpeechRecognizer.hpp"

#include "SpeechToText/SpeechTypes.hpp"
#include "Utils/Utf8Path.hpp"
#include "nlohmann/json.hpp"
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
    return recognize(samples, sampleCount).text;
}

auto SpeechRecognizer::recognize(
    const int16_t* samples, std::size_t sampleCount
) -> RecognitionResult
{
    const int bytes = static_cast<int>(sampleCount * sizeof(int16_t));

    const int accepted =
        vosk_recognizer_accept_waveform(recognizer_, reinterpret_cast<const char*>(samples), bytes);

    if (accepted != 0)
    {
        return parseResult(vosk_recognizer_result(recognizer_), true);
    }

    return parseResult(vosk_recognizer_partial_result(recognizer_), false);
}

auto SpeechRecognizer::finalize() -> std::string
{
    return flush().text;
}

auto SpeechRecognizer::flush() -> RecognitionResult
{
    return parseResult(vosk_recognizer_final_result(recognizer_), true);
}

void SpeechRecognizer::setEndpointer(
    const SpeechEndpointer& endpointer
)
{
    endpointer_ = endpointer;
    configure(recognizer_);
}

auto SpeechRecognizer::knowsWord(
    const std::string& word
) const -> bool
{
    std::string lower = word;
    for (char& character : lower)
    {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    return !lower.empty() && vosk_model_find_word(model_, lower.c_str()) >= 0;
}

auto SpeechRecognizer::parseResult(
    const char* json, bool isFinal
) -> RecognitionResult
{
    RecognitionResult result{.isFinal = isFinal};
    if (json == nullptr)
    {
        return result;
    }

    const auto parsed = nlohmann::json::parse(json, nullptr, false);
    if (!parsed.is_object())
    {
        return result;
    }

    const char* textKey = isFinal ? "text" : "partial";
    const char* wordsKey = isFinal ? "result" : "partial_result";
    if (const auto text = parsed.find(textKey); text != parsed.end() && text->is_string())
    {
        result.text = removeUnknownWords(text->get<std::string>());
    }

    const auto words = parsed.find(wordsKey);
    if (words == parsed.end() || !words->is_array())
    {
        return result;
    }

    for (const auto& entry : *words)
    {
        if (!entry.is_object() || !entry.contains("word") || !entry.at("word").is_string())
        {
            continue;
        }
        result.words.push_back({
            .text = entry.at("word").get<std::string>(),
            .confidence = entry.value("conf", 1.0F),
            .startSeconds = entry.value("start", 0.0F),
            .endSeconds = entry.value("end", 0.0F),
        });
    }

    return result;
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
    VoskRecognizer* recognizer = grammar.empty()
                                     ? vosk_recognizer_new(model_, rate)
                                     : vosk_recognizer_new_grm(model_, rate, grammar.c_str());
    configure(recognizer);
    return recognizer;
}

void SpeechRecognizer::configure(
    VoskRecognizer* recognizer
) const
{
    if (recognizer == nullptr)
    {
        return;
    }

    vosk_recognizer_set_words(recognizer, 1);
    vosk_recognizer_set_partial_words(recognizer, 1);
    if (endpointer_)
    {
        vosk_recognizer_set_endpointer_mode(
            recognizer, static_cast<VoskEndpointerMode>(endpointer_->mode)
        );
        vosk_recognizer_set_endpointer_delays(
            recognizer,
            endpointer_->startMaxSeconds,
            endpointer_->endSilenceSeconds,
            endpointer_->maxSeconds
        );
    }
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
