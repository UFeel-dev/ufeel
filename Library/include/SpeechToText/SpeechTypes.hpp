#ifndef SPEECHTOTEXT_SPEECHTYPES_HPP
#define SPEECHTOTEXT_SPEECHTYPES_HPP

#include <cstdint>
#include <string>
#include <vector>

struct RecognizedWord
{
    std::string text;
    float confidence = 0.0F;
    float startSeconds = 0.0F;
    float endSeconds = 0.0F;
};

/** words keeps "[unk]" entries, text drops them. */
struct RecognitionResult
{
    bool isFinal = false;
    std::string text;
    std::vector<RecognizedWord> words;
};

/** Vosk end-of-utterance detection. mode is a VoskEndpointerMode value. */
struct SpeechEndpointer
{
    int mode = 0;
    float startMaxSeconds = 5.0F;
    float endSilenceSeconds = 0.5F;
    float maxSeconds = 20.0F;
};

/** A partial or final hypothesis of one utterance. Levels are RMS values from 0 to 1. */
struct SpeechUtterance
{
    std::int64_t id = 0;
    bool isFinal = false;
    std::string text;
    std::vector<RecognizedWord> words;
    float peakLevel = 0.0F;
    float meanLevel = 0.0F;
    std::int64_t timestampMilliseconds = 0;
};

#endif // SPEECHTOTEXT_SPEECHTYPES_HPP
