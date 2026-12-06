#include "SpeechToText/SpeechRecognizer.hpp"
#include "TestDoubles.hpp"
#include "vosk_api.h"

#include <array>
#include <cstdint>
#include <gtest/gtest.h>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

struct FakeVoskState
{
    bool modelCreationSucceeds = true;
    bool recognizerCreationSucceeds = true;
    bool finalizedResultIsNull = false;
    bool resultIsNull = false;
    bool partialResultIsNull = false;

    int modelHandle = 1;
    int recognizerHandle = 2;

    bool modelFree = false;
    bool recognizerFree = false;
    bool recognizerReset = false;

    int waveformResult = 0;

    std::string finalResult = R"({"text": "hello world"})";
    std::string partialResult = R"({"partial": "hello"})";
    std::string finalizedResult = R"({"text": "final sentence"})";

    int lastSampleCount = 0;
    float recognizerSampleRate = 0.0F;
    std::string grammar;
    std::set<std::string> missingWords;
    bool wordsEnabled = false;
    bool partialWordsEnabled = false;
    int endpointerMode = -1;
    float endpointerStartMax = 0.0F;
    float endpointerEnd = 0.0F;
    float endpointerMax = 0.0F;
};

auto fakeVoskState() -> FakeVoskState&
{
    static FakeVoskState state;
    return state;
}

auto fakeModel() -> VoskModel*
{
    return reinterpret_cast<VoskModel*>(&fakeVoskState().modelHandle);
}

auto fakeRecognizer() -> VoskRecognizer*
{
    return reinterpret_cast<VoskRecognizer*>(&fakeVoskState().recognizerHandle);
}

} // namespace

namespace speech_to_text_test
{

void VoskFake::reset()
{
    FakeVoskState& state = fakeVoskState();
    state.modelCreationSucceeds = true;
    state.recognizerCreationSucceeds = true;
    state.finalizedResultIsNull = false;
    state.resultIsNull = false;
    state.partialResultIsNull = false;
    state.modelFree = false;
    state.recognizerFree = false;
    state.recognizerReset = false;
    state.waveformResult = 0;
    state.finalResult = R"({"text": "hello world"})";
    state.partialResult = R"({"partial": "hello"})";
    state.finalizedResult = R"({"text": "final sentence"})";
    state.lastSampleCount = 0;
    state.recognizerSampleRate = 0.0F;
    state.grammar.clear();
    state.missingWords.clear();
    state.wordsEnabled = false;
    state.partialWordsEnabled = false;
    state.endpointerMode = -1;
    state.endpointerStartMax = 0.0F;
    state.endpointerEnd = 0.0F;
    state.endpointerMax = 0.0F;
}

void VoskFake::setRecognizerCreationSucceeds(
    bool succeeds
)
{
    fakeVoskState().recognizerCreationSucceeds = succeeds;
}

void VoskFake::setModelCreationSucceeds(
    bool succeeds
)
{
    fakeVoskState().modelCreationSucceeds = succeeds;
}

auto VoskFake::recognizerSampleRate() -> float
{
    return fakeVoskState().recognizerSampleRate;
}

auto VoskFake::modelFreed() -> bool
{
    return fakeVoskState().modelFree;
}

auto VoskFake::grammar() -> std::string
{
    return fakeVoskState().grammar;
}

auto VoskFake::wordsEnabled() -> bool
{
    return fakeVoskState().wordsEnabled && fakeVoskState().partialWordsEnabled;
}

auto VoskFake::endpointerMode() -> int
{
    return fakeVoskState().endpointerMode;
}

auto VoskFake::endpointerEndSeconds() -> float
{
    return fakeVoskState().endpointerEnd;
}

void VoskFake::setFinalizedResult(
    const std::string& result
)
{
    fakeVoskState().finalizedResult = result;
    fakeVoskState().finalizedResultIsNull = false;
}

void VoskFake::setFinalResult(
    const std::string& result
)
{
    fakeVoskState().finalResult = result;
    fakeVoskState().resultIsNull = false;
}

void VoskFake::setPartialResult(
    const std::string& result
)
{
    fakeVoskState().partialResult = result;
    fakeVoskState().partialResultIsNull = false;
}

void VoskFake::setResultNull(
    bool isNull
)
{
    fakeVoskState().resultIsNull = isNull;
}

void VoskFake::setPartialResultNull(
    bool isNull
)
{
    fakeVoskState().partialResultIsNull = isNull;
}

void VoskFake::setWaveformResult(
    int result
)
{
    fakeVoskState().waveformResult = result;
}

} // namespace speech_to_text_test

void vosk_model_free(
    VoskModel* model
)
{
    (void)model;
    fakeVoskState().modelFree = true;
}

void vosk_recognizer_free(
    VoskRecognizer* recognizer
)
{
    (void)recognizer;
    fakeVoskState().recognizerFree = true;
}

auto vosk_model_new(
    const char* model_path // NOLINT(readability-identifier-naming)
) -> VoskModel*
{
    (void)model_path;
    if (!fakeVoskState().modelCreationSucceeds)
    {
        return nullptr;
    }

    return fakeModel();
}

auto vosk_recognizer_new(
    VoskModel* model, float sample_rate // NOLINT(readability-identifier-naming)
) -> VoskRecognizer*
{
    (void)model;
    if (!fakeVoskState().recognizerCreationSucceeds)
    {
        return nullptr;
    }

    fakeVoskState().recognizerSampleRate = sample_rate;
    fakeVoskState().grammar.clear();

    return fakeRecognizer();
}

auto vosk_recognizer_new_grm(
    VoskModel* model,
    float sample_rate, // NOLINT(readability-identifier-naming)
    const char* grammar
) -> VoskRecognizer*
{
    (void)model;
    if (!fakeVoskState().recognizerCreationSucceeds)
    {
        return nullptr;
    }

    fakeVoskState().recognizerSampleRate = sample_rate;
    fakeVoskState().grammar = grammar;

    return fakeRecognizer();
}

auto vosk_model_find_word(
    VoskModel* model, const char* word
) -> int
{
    (void)model;
    return fakeVoskState().missingWords.contains(word) ? -1 : 1;
}

auto vosk_recognizer_accept_waveform(
    VoskRecognizer* recognizer, const char* data, int length
) -> int
{
    (void)recognizer;
    (void)data;
    fakeVoskState().lastSampleCount = length;
    return fakeVoskState().waveformResult;
}

auto vosk_recognizer_result(
    VoskRecognizer* recognizer
) -> const char*
{
    (void)recognizer;
    if (fakeVoskState().resultIsNull)
    {
        return nullptr;
    }

    return fakeVoskState().finalResult.c_str();
}

auto vosk_recognizer_partial_result(
    VoskRecognizer* recognizer
) -> const char*
{
    (void)recognizer;
    if (fakeVoskState().partialResultIsNull)
    {
        return nullptr;
    }

    return fakeVoskState().partialResult.c_str();
}

auto vosk_recognizer_final_result(
    VoskRecognizer* recognizer
) -> const char*
{
    (void)recognizer;
    if (fakeVoskState().finalizedResultIsNull)
    {
        return nullptr;
    }

    return fakeVoskState().finalizedResult.c_str();
}

void vosk_recognizer_reset(
    VoskRecognizer* recognizer
)
{
    (void)recognizer;
    fakeVoskState().recognizerReset = true;
}

void vosk_recognizer_set_words(
    VoskRecognizer* recognizer, int words
)
{
    (void)recognizer;
    fakeVoskState().wordsEnabled = words != 0;
}

void vosk_recognizer_set_partial_words(
    VoskRecognizer* recognizer,
    int partial_words // NOLINT(readability-identifier-naming)
)
{
    (void)recognizer;
    fakeVoskState().partialWordsEnabled = partial_words != 0;
}

void vosk_recognizer_set_endpointer_mode(
    VoskRecognizer* recognizer, VoskEndpointerMode mode
)
{
    (void)recognizer;
    fakeVoskState().endpointerMode = static_cast<int>(mode);
}

void vosk_recognizer_set_endpointer_delays(
    VoskRecognizer* recognizer,
    float t_start_max, // NOLINT(readability-identifier-naming)
    float t_end,       // NOLINT(readability-identifier-naming)
    float t_max        // NOLINT(readability-identifier-naming)
)
{
    (void)recognizer;
    fakeVoskState().endpointerStartMax = t_start_max;
    fakeVoskState().endpointerEnd = t_end;
    fakeVoskState().endpointerMax = t_max;
}

namespace
{

class TestSpeechRecognizer : public ::testing::Test
{
protected:

    void SetUp() override
    {
        speech_to_text_test::VoskFake::reset();
    }
};

TEST_F(
    TestSpeechRecognizer, ConstructorSucceeds
)
{
    EXPECT_NO_THROW(const SpeechRecognizer recognizer("fake-model-path"));
}

TEST_F(
    TestSpeechRecognizer, ConstructorThrowsWhenModelCreationFails
)
{
    fakeVoskState().modelCreationSucceeds = false;

    EXPECT_THROW(const SpeechRecognizer recognizer("invalid-model-path"), std::runtime_error);

    EXPECT_FALSE(fakeVoskState().modelFree);
}

TEST_F(
    TestSpeechRecognizer, ConstructorThrowsWhenRecognizerCreationFails
)
{
    fakeVoskState().recognizerCreationSucceeds = false;

    EXPECT_THROW(const SpeechRecognizer recognizer("fake-model-path"), std::runtime_error);

    EXPECT_TRUE(fakeVoskState().modelFree);
}

TEST_F(
    TestSpeechRecognizer, DestructorFreesRecognizerAndModel
)
{
    {
        const SpeechRecognizer recognizer("fake-model-path");
    }

    EXPECT_TRUE(fakeVoskState().recognizerFree);
    EXPECT_TRUE(fakeVoskState().modelFree);
}

TEST_F(
    TestSpeechRecognizer, ResetCallsVoskReset
)
{
    SpeechRecognizer recognizer("fake-model-path");

    recognizer.reset();

    EXPECT_TRUE(fakeVoskState().recognizerReset);
}

TEST_F(
    TestSpeechRecognizer, ProcessReturnsPartialText
)
{
    constexpr std::array<int16_t, 3> samples{100, 200, 300};

    SpeechRecognizer recognizer("fake-model-path");

    fakeVoskState().waveformResult = 0;

    EXPECT_EQ(recognizer.process(samples.data(), samples.size()), "hello");

    EXPECT_EQ(fakeVoskState().lastSampleCount, 3 * sizeof(int16_t));
}

TEST_F(
    TestSpeechRecognizer, ProcessReturnsFinalText
)
{
    constexpr std::array<int16_t, 3> samples{100, 200, 300};

    SpeechRecognizer recognizer("fake-model-path");

    fakeVoskState().waveformResult = 1;

    EXPECT_EQ(recognizer.process(samples.data(), samples.size()), "hello world");
}

TEST_F(
    TestSpeechRecognizer, ProcessReturnsEmptyTextWhenJsonKeyIsMissing
)
{
    fakeVoskState().partialResult = R"({"other": "value"})";

    constexpr std::array<int16_t, 1> samples{100};

    SpeechRecognizer recognizer("fake-model-path");

    fakeVoskState().waveformResult = 0;

    EXPECT_TRUE(recognizer.process(samples.data(), samples.size()).empty());
}

TEST_F(
    TestSpeechRecognizer, ProcessReturnsEmptyTextForNullOrMalformedJson
)
{
    constexpr std::array<int16_t, 1> samples{100};
    SpeechRecognizer recognizer("fake-model-path");

    speech_to_text_test::VoskFake::setPartialResultNull(true);
    EXPECT_TRUE(recognizer.process(samples.data(), samples.size()).empty());

    speech_to_text_test::VoskFake::setPartialResult(R"({"partial": )");
    EXPECT_TRUE(recognizer.process(samples.data(), samples.size()).empty());

    speech_to_text_test::VoskFake::setPartialResult(R"({"partial": "unfinished)");
    EXPECT_TRUE(recognizer.process(samples.data(), samples.size()).empty());

    speech_to_text_test::VoskFake::setWaveformResult(1);
    speech_to_text_test::VoskFake::setResultNull(true);
    EXPECT_TRUE(recognizer.process(samples.data(), samples.size()).empty());
}

TEST_F(
    TestSpeechRecognizer, FinalizeReturnsEmptyTextWhenJsonIsNull
)
{
    fakeVoskState().finalizedResultIsNull = true;

    SpeechRecognizer recognizer("fake-model-path");

    EXPECT_TRUE(recognizer.finalize().empty());
}

TEST_F(
    TestSpeechRecognizer, SampleRateChangeRecreatesTheRecognizer
)
{
    SpeechRecognizer recognizer("fake-model-path");
    EXPECT_FLOAT_EQ(fakeVoskState().recognizerSampleRate, 16000.0F);

    EXPECT_TRUE(recognizer.setSampleRate(16000.0));
    EXPECT_FALSE(fakeVoskState().recognizerFree);

    EXPECT_TRUE(recognizer.setSampleRate(48000.0));
    EXPECT_TRUE(fakeVoskState().recognizerFree);
    EXPECT_FLOAT_EQ(fakeVoskState().recognizerSampleRate, 48000.0F);
}

TEST_F(
    TestSpeechRecognizer, SampleRateChangeKeepsTheRecognizerOnFailure
)
{
    SpeechRecognizer recognizer("fake-model-path");
    fakeVoskState().recognizerCreationSucceeds = false;

    EXPECT_FALSE(recognizer.setSampleRate(48000.0));
    EXPECT_FALSE(fakeVoskState().recognizerFree);
    EXPECT_FLOAT_EQ(fakeVoskState().recognizerSampleRate, 16000.0F);

    fakeVoskState().recognizerCreationSucceeds = true;
    EXPECT_TRUE(recognizer.setSampleRate(48000.0));
}

TEST_F(
    TestSpeechRecognizer, VocabularyBuildsAGrammarOfTheKnownPhrases
)
{
    SpeechRecognizer recognizer("fake-model-path");
    fakeVoskState().missingWords = {"xyzzy"};

    EXPECT_TRUE(recognizer.setVocabulary({"Open  the Door", "say xyzzy", "say \"hi\""}));

    EXPECT_EQ(fakeVoskState().grammar, R"(["open the door","say \"hi\"","[unk]"])");
}

TEST_F(
    TestSpeechRecognizer, VocabularyWithoutKnownPhrasesKeepsTheRecognizer
)
{
    SpeechRecognizer recognizer("fake-model-path");
    ASSERT_TRUE(recognizer.setVocabulary({"open the door"}));
    fakeVoskState().missingWords = {"xyzzy"};

    EXPECT_FALSE(recognizer.setVocabulary({"xyzzy", "   "}));

    EXPECT_EQ(fakeVoskState().grammar, R"(["open the door","[unk]"])");
}

TEST_F(
    TestSpeechRecognizer, EmptyVocabularyRestoresDictation
)
{
    SpeechRecognizer recognizer("fake-model-path");
    ASSERT_TRUE(recognizer.setVocabulary({"open the door"}));

    EXPECT_TRUE(recognizer.setVocabulary({}));

    EXPECT_TRUE(fakeVoskState().grammar.empty());
}

TEST_F(
    TestSpeechRecognizer, SampleRateChangeKeepsTheVocabulary
)
{
    SpeechRecognizer recognizer("fake-model-path");
    ASSERT_TRUE(recognizer.setVocabulary({"open the door"}));

    ASSERT_TRUE(recognizer.setSampleRate(48000.0));

    EXPECT_EQ(fakeVoskState().grammar, R"(["open the door","[unk]"])");
}

TEST_F(
    TestSpeechRecognizer, UnknownWordsAreRemovedFromTheText
)
{
    SpeechRecognizer recognizer("fake-model-path");
    fakeVoskState().finalizedResult = R"({"text": "[unk] open the door [unk]"})";
    fakeVoskState().partialResult = R"({"partial": "[unk]"})";

    EXPECT_EQ(recognizer.finalize(), "open the door");
    std::vector<int16_t> samples(16);
    EXPECT_TRUE(recognizer.process(samples.data(), samples.size()).empty());
}

TEST_F(
    TestSpeechRecognizer, RecognizersReportWordDetails
)
{
    const SpeechRecognizer recognizer("fake-model-path");

    EXPECT_TRUE(speech_to_text_test::VoskFake::wordsEnabled());
}

TEST_F(
    TestSpeechRecognizer, ParseResultReadsFinalWords
)
{
    const auto result = SpeechRecognizer::parseResult(
        R"({"result": [{"conf": 0.91, "end": 1.2, "start": 0.6, "word": "boule"},)"
        R"( {"conf": 0.4, "end": 1.5, "start": 1.2, "word": "[unk]"}], "text": "boule [unk]"})",
        true
    );

    EXPECT_TRUE(result.isFinal);
    EXPECT_EQ(result.text, "boule");
    ASSERT_EQ(result.words.size(), 2U);
    EXPECT_EQ(result.words.at(0).text, "boule");
    EXPECT_FLOAT_EQ(result.words.at(0).confidence, 0.91F);
    EXPECT_FLOAT_EQ(result.words.at(0).startSeconds, 0.6F);
    EXPECT_FLOAT_EQ(result.words.at(0).endSeconds, 1.2F);
    EXPECT_EQ(result.words.at(1).text, "[unk]");
}

TEST_F(
    TestSpeechRecognizer, ParseResultReadsPartialWordsWithoutConfidence
)
{
    const auto result = SpeechRecognizer::parseResult(
        R"({"partial": "boule de", "partial_result": [{"end": 0.5, "start": 0.1, "word": "boule"},)"
        R"( {"end": 0.7, "start": 0.5, "word": "de"}]})",
        false
    );

    EXPECT_FALSE(result.isFinal);
    EXPECT_EQ(result.text, "boule de");
    ASSERT_EQ(result.words.size(), 2U);
    EXPECT_FLOAT_EQ(result.words.at(1).confidence, 1.0F);
}

TEST_F(
    TestSpeechRecognizer, ParseResultIgnoresMalformedWords
)
{
    const auto result = SpeechRecognizer::parseResult(
        R"({"result": [{"conf": 1}, 3, {"word": "feu"}], "text": "feu"})", true
    );

    ASSERT_EQ(result.words.size(), 1U);
    EXPECT_EQ(result.words.at(0).text, "feu");
    EXPECT_TRUE(SpeechRecognizer::parseResult("[1, 2]", true).words.empty());
    EXPECT_TRUE(SpeechRecognizer::parseResult(nullptr, false).text.empty());
}

TEST_F(
    TestSpeechRecognizer, EndpointerAppliesNowAndToNewRecognizers
)
{
    SpeechRecognizer recognizer("fake-model-path");

    recognizer.setEndpointer({.mode = 1, .endSilenceSeconds = 0.25F});
    EXPECT_EQ(speech_to_text_test::VoskFake::endpointerMode(), 1);
    EXPECT_FLOAT_EQ(speech_to_text_test::VoskFake::endpointerEndSeconds(), 0.25F);

    speech_to_text_test::VoskFake::reset();
    ASSERT_TRUE(recognizer.setSampleRate(48000.0));
    EXPECT_EQ(speech_to_text_test::VoskFake::endpointerMode(), 1);
}

TEST_F(
    TestSpeechRecognizer, KnowsWordLowercasesAndChecksTheModel
)
{
    const SpeechRecognizer recognizer("fake-model-path");
    fakeVoskState().missingWords = {"xyzzy"};

    EXPECT_TRUE(recognizer.knowsWord("Feu"));
    EXPECT_FALSE(recognizer.knowsWord("XYZZY"));
    EXPECT_FALSE(recognizer.knowsWord(""));
}

} // namespace
