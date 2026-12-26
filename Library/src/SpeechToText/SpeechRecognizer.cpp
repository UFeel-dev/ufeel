#include "SpeechToText/SpeechRecognizer.hpp"

#include "SpeechToText/SpeechTypes.hpp"
#include "Utils/Utf8Path.hpp"
#include "nlohmann/json.hpp"
#include "nlohmann/json_fwd.hpp"
#include "vosk_api.h"

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <locale.h> // NOLINT(modernize-deprecated-headers): uselocale is not in <clocale>
#endif

namespace
{

constexpr const char* kUnknownWord = "[unk]";

// ! vosk writes its JSON with the decimal separator of the locale, and a comma breaks it
class ClassicNumbers
{
public:

    ClassicNumbers(const ClassicNumbers&) = delete;
    ClassicNumbers(ClassicNumbers&&) = delete;
    auto operator=(const ClassicNumbers&) -> ClassicNumbers& = delete;
    auto operator=(ClassicNumbers&&) -> ClassicNumbers& = delete;

#ifdef _WIN32
    ClassicNumbers() = default;
    ~ClassicNumbers() = default;
#else
    ClassicNumbers()
        : previous_(::uselocale(classic()))
    {
    }

    ~ClassicNumbers()
    {
        ::uselocale(previous_);
    }

private:

    static auto classic() -> locale_t
    {
        static const locale_t locale = ::newlocale(LC_ALL_MASK, "C", nullptr);
        return locale;
    }

    locale_t previous_;
#endif
};

// * ASCII and the accented letters of Latin-1, which UTF-8 stores as 0xC3 and a second byte
auto lowercase(
    std::string text
) -> std::string
{
    constexpr unsigned char latin1Lead = 0xC3;
    constexpr unsigned char multiplicationSign = 0x97;
    constexpr int toLowercase = 0x20;

    unsigned char previous = 0;
    for (char& character : text)
    {
        const auto byte = static_cast<unsigned char>(character);
        if (previous == latin1Lead && byte >= 0x80 && byte <= 0x9E && byte != multiplicationSign)
        {
            character = static_cast<char>(byte + toLowercase);
        }
        else if (byte < 0x80)
        {
            character = static_cast<char>(std::tolower(byte));
        }
        previous = byte;
    }
    return text;
}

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
    [[maybe_unused]] const ClassicNumbers numbers;
    const int bytes = static_cast<int>(sampleCount * sizeof(int16_t));

    const int accepted =
        vosk_recognizer_accept_waveform(recognizer_, reinterpret_cast<const char*>(samples), bytes);
    streamSamples_ += sampleCount;

    RecognitionResult hypothesis{.text = heard_.text};
    bool speaking = false;
    if (accepted != 0)
    {
        append(heard_, parseResult(vosk_recognizer_result(recognizer_), true));
        hypothesis.text = heard_.text;
    }
    else
    {
        RecognitionResult partial = parseResult(vosk_recognizer_partial_result(recognizer_), false);
        speaking = !partial.text.empty();
        partial.words.clear();
        append(hypothesis, std::move(partial));
    }

    if (!speaking && heard_.text.empty() && heard_.words.empty())
    {
        utteranceStartSample_ = streamSamples_;
        return hypothesis;
    }

    const double now = static_cast<double>(streamSamples_) / sampleRate_;
    const double elapsed = now - (static_cast<double>(utteranceStartSample_) / sampleRate_);
    if (elapsed >= endpointer_.maxSeconds)
    {
        return takeUtterance(
            speaking ? parseResult(vosk_recognizer_final_result(recognizer_), true)
                     : RecognitionResult{}
        );
    }
    if (!speaking && (heard_.words.empty() ||
                      now - heard_.words.back().endSeconds >= endpointer_.endSilenceSeconds))
    {
        return takeUtterance({});
    }
    return hypothesis;
}

auto SpeechRecognizer::takeUtterance(
    RecognitionResult last
) -> RecognitionResult
{
    RecognitionResult utterance = std::move(heard_);
    append(utterance, std::move(last));
    utterance.isFinal = true;
    startUtterance();
    return utterance;
}

void SpeechRecognizer::startUtterance()
{
    heard_ = {};
    utteranceStartSample_ = streamSamples_;
}

void SpeechRecognizer::append(
    RecognitionResult& utterance, RecognitionResult part
)
{
    if (!part.text.empty())
    {
        utterance.text =
            utterance.text.empty() ? std::move(part.text) : utterance.text + ' ' + part.text;
    }
    utterance.words.insert(
        utterance.words.end(),
        std::make_move_iterator(part.words.begin()),
        std::make_move_iterator(part.words.end())
    );
}

auto SpeechRecognizer::finalize() -> std::string
{
    return flush().text;
}

auto SpeechRecognizer::flush() -> RecognitionResult
{
    [[maybe_unused]] const ClassicNumbers numbers;
    return takeUtterance(parseResult(vosk_recognizer_final_result(recognizer_), true));
}

void SpeechRecognizer::setEndpointer(
    const SpeechEndpointer& endpointer
)
{
    endpointer_ = endpointer;
}

auto SpeechRecognizer::knowsWord(
    const std::string& word
) const -> bool
{
    const std::string lower = lowercase(word);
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
    startUtterance();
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

    replaceRecognizer(recognizer);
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

    replaceRecognizer(recognizer);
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
            word = lowercase(std::move(word));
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
)
{
    if (recognizer == nullptr)
    {
        return;
    }

    vosk_recognizer_set_words(recognizer, 1);
}

void SpeechRecognizer::replaceRecognizer(
    VoskRecognizer* recognizer
)
{
    vosk_recognizer_free(recognizer_);
    recognizer_ = recognizer;
    streamSamples_ = 0;
    startUtterance();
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
