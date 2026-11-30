#ifndef SPEECHTOTEXT_SPEECHRECOGNIZER_HPP
#define SPEECHTOTEXT_SPEECHRECOGNIZER_HPP

#include "SpeechToText/AudioSource.hpp"
#include "vosk_api.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class SpeechRecognizer
{
public:

    explicit SpeechRecognizer(const std::string& modelPath);

    ~SpeechRecognizer();

    SpeechRecognizer(const SpeechRecognizer&) = delete;
    auto operator=(const SpeechRecognizer&) -> SpeechRecognizer& = delete;

    SpeechRecognizer(SpeechRecognizer&&) = delete;
    auto operator=(SpeechRecognizer&&) -> SpeechRecognizer& = delete;

    auto process(const int16_t* samples, std::size_t sampleCount) -> std::string;

    auto finalize() -> std::string;
    void reset();

    /** Keeps the current recognizer on failure. */
    [[nodiscard]] auto setSampleRate(double sampleRate) -> bool;

    /** Empty restores free dictation. Phrases with a word missing from the model are dropped.
     * False, keeping the current recognizer, when no phrase is left. */
    [[nodiscard]] auto setVocabulary(const std::vector<std::string>& phrases) -> bool;

    [[nodiscard]] static auto grammarJson(const std::vector<std::string>& phrases) -> std::string;

private:

    VoskModel* model_ = nullptr;
    VoskRecognizer* recognizer_ = nullptr;
    double sampleRate_ = AudioSource::defaultSampleRate;
    std::string grammar_;

    [[nodiscard]] auto knownPhrases(const std::vector<std::string>& phrases) const
        -> std::vector<std::string>;

    [[nodiscard]] auto createRecognizer(double sampleRate, const std::string& grammar) const
        -> VoskRecognizer*;

    static auto removeUnknownWords(const std::string& text) -> std::string;

    static auto extractText(const char* json, const char* key) -> std::string;

    static auto extractFinalText(const char* json) -> std::string;

    static auto extractPartialText(const char* json) -> std::string;
};

#endif // SPEECHTOTEXT_SPEECHRECOGNIZER_HPP
