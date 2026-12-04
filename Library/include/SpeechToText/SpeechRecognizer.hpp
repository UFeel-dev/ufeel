#ifndef SPEECHTOTEXT_SPEECHRECOGNIZER_HPP
#define SPEECHTOTEXT_SPEECHRECOGNIZER_HPP

#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "vosk_api.h"

#include <cstddef>
#include <cstdint>
#include <optional>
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
    auto recognize(const int16_t* samples, std::size_t sampleCount) -> RecognitionResult;

    auto finalize() -> std::string;
    auto flush() -> RecognitionResult;
    void reset();

    void setEndpointer(const SpeechEndpointer& endpointer);
    [[nodiscard]] auto knowsWord(const std::string& word) const -> bool;

    [[nodiscard]] static auto parseResult(const char* json, bool isFinal) -> RecognitionResult;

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
    std::optional<SpeechEndpointer> endpointer_;

    [[nodiscard]] auto knownPhrases(const std::vector<std::string>& phrases) const
        -> std::vector<std::string>;

    [[nodiscard]] auto createRecognizer(double sampleRate, const std::string& grammar) const
        -> VoskRecognizer*;

    void configure(VoskRecognizer* recognizer) const;

    static auto removeUnknownWords(const std::string& text) -> std::string;
};

#endif // SPEECHTOTEXT_SPEECHRECOGNIZER_HPP
