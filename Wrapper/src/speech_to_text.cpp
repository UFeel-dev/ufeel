#include "DataProcessor.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "ufeel.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

using ufeel::internal::guarded;
using ufeel::internal::guardedFeature;
using ufeel::internal::guardedVoid;
using ufeel::internal::isNonEmpty;
using ufeel::internal::ProcessorBackend;
using ufeel::internal::toUFeelStatus;

namespace
{

auto toUFeelSpeechStatus(
    SpeechToTextStatus status
) -> int32_t
{
    switch (status)
    {
    case SpeechToTextStatus::Disabled:
        return UFEEL_SPEECH_STATUS_DISABLED;
    case SpeechToTextStatus::NoSpeech:
        return UFEEL_SPEECH_STATUS_NO_SPEECH;
    case SpeechToTextStatus::Valid:
        return UFEEL_SPEECH_STATUS_VALID;
    }
    return UFEEL_SPEECH_STATUS_INTERNAL_ERROR;
}

void clearSpeechPayload(
    UFeelSpeechToTextResult& result
)
{
    std::free(result.speech);
    result = {};
}

void clearUtterancePayload(
    UFeelSpeechUtterance& utterance
)
{
    if (utterance.words != nullptr)
    {
        for (auto& word : std::span(utterance.words, static_cast<std::size_t>(utterance.wordCount)))
        {
            std::free(word.word);
        }
        delete[] utterance.words;
    }
    std::free(utterance.text);
    utterance = {};
}

auto fillUtterance(
    UFeelProcessor& processor, const SpeechUtterance& source, UFeelSpeechUtterance& output
) -> int32_t
{
    if (source.words.size() > static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
    {
        return UFEEL_STATUS_INTERNAL_ERROR;
    }

    output.utteranceId = source.id;
    output.isFinal = source.isFinal ? 1 : 0;
    output.peakLevel = source.peakLevel;
    output.meanLevel = source.meanLevel;
    output.timestampMilliseconds = source.timestampMilliseconds;
    output.text = processor.allocator->duplicateString(source.text);
    if (output.text == nullptr)
    {
        return UFEEL_STATUS_INTERNAL_ERROR;
    }
    if (source.words.empty())
    {
        return UFEEL_STATUS_OK;
    }

    output.words = processor.allocator->allocateSpeechWords(source.words.size());
    if (output.words == nullptr)
    {
        return UFEEL_STATUS_INTERNAL_ERROR;
    }
    output.wordCount = static_cast<int32_t>(source.words.size());

    auto word = source.words.begin();
    for (auto& target : std::span(output.words, source.words.size()))
    {
        target.word = processor.allocator->duplicateString(word->text);
        if (target.word == nullptr)
        {
            return UFEEL_STATUS_INTERNAL_ERROR;
        }
        target.confidence = word->confidence;
        target.start = word->startSeconds;
        target.end = word->endSeconds;
        ++word;
    }

    return UFEEL_STATUS_OK;
}

void clearMicrophonesPayload(
    UFeelMicrophonesResult& result
)
{
    if (result.microphones != nullptr)
    {
        for (auto& microphone :
             std::span(result.microphones, static_cast<std::size_t>(result.count)))
        {
            std::free(microphone.id);
            std::free(microphone.name);
        }
        delete[] result.microphones;
    }

    result = {};
}

} // namespace

extern "C" {

auto ufeel_update_speech_to_text(
    UFeelProcessor* processor
) -> int32_t
{
    return guarded(
        "ufeel_update_speech_to_text",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            const auto updateStatus = processor->processor->updateSpeechToText();
            if (updateStatus != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(updateStatus);
            }

            return processor->processor->getSpeechToText().status == SpeechToTextStatus::Valid
                       ? UFEEL_STATUS_OK
                       : UFEEL_STATUS_NO_SPEECH;
        }
    );
}

auto ufeel_set_speech_to_text_enabled(
    UFeelProcessor* processor, int32_t enabled
) -> int32_t
{
    return guarded(
        "ufeel_set_speech_to_text_enabled",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, enabled] -> UFeelStatus {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            processor->processor->toggleSpeechToText(enabled != 0);
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_set_speech_vocabulary(
    UFeelProcessor* processor, const char* const* utf8Phrases, int32_t count
) -> int32_t
{
    return guarded(
        "ufeel_set_speech_vocabulary",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, utf8Phrases, count] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            if (count < 0 || (count > 0 && utf8Phrases == nullptr))
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }

            std::vector<std::string> phrases;
            phrases.reserve(static_cast<std::size_t>(count));
            for (const char* phrase : std::span(utf8Phrases, static_cast<std::size_t>(count)))
            {
                if (phrase == nullptr)
                {
                    return UFEEL_STATUS_INVALID_ARGUMENT;
                }
                phrases.emplace_back(phrase);
            }

            return toUFeelStatus(processor->processor->setSpeechVocabulary(phrases));
        }
    );
}

auto ufeel_set_speech_clear_delay(
    UFeelProcessor* processor, int32_t milliseconds
) -> int32_t
{
    return guarded(
        "ufeel_set_speech_clear_delay",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, milliseconds] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            return toUFeelStatus(
                processor->processor->setSpeechClearDelay(std::chrono::milliseconds(milliseconds))
            );
        }
    );
}

auto ufeel_set_speech_model(
    UFeelProcessor* processor, const char* utf8SpeechModelPath
) -> int32_t
{
    return guardedFeature<Speech>(
        "ufeel_set_speech_model",
        processor,
        isNonEmpty(utf8SpeechModelPath),
        [utf8SpeechModelPath](ProcessorBackend& backend) -> int32_t {
            return toUFeelStatus(backend.setSpeechModel(utf8SpeechModelPath));
        }
    );
}

auto ufeel_get_speech_to_text_result(
    UFeelProcessor* processor, UFeelSpeechToTextResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_speech_to_text_result",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, result] -> int32_t {
            if (result == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }
            clearSpeechPayload(*result);
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }
            if (!processor->processor->isSupported(Speech))
            {
                result->status = UFEEL_SPEECH_STATUS_UNSUPPORTED_FEATURE;
                return UFEEL_STATUS_NO_SPEECH;
            }

            const auto& speech = processor->processor->getSpeechToText();
            result->status = toUFeelSpeechStatus(speech.status);
            result->speech = processor->allocator->duplicateString(speech.text);
            if (result->speech == nullptr)
            {
                return UFEEL_STATUS_INTERNAL_ERROR;
            }

            return speech.status == SpeechToTextStatus::Valid ? UFEEL_STATUS_OK
                                                              : UFEEL_STATUS_NO_SPEECH;
        }
    );
}

auto ufeel_create_speech_to_text_result() -> UFeelSpeechToTextResult*
{
    return guarded(
        "ufeel_create_speech_to_text_result",
        static_cast<UFeelSpeechToTextResult*>(nullptr),
        [] -> UFeelSpeechToTextResult* {
            auto* result = new UFeelSpeechToTextResult{};
            *result = {};

            return result;
        }
    );
}

void ufeel_free_speech_to_text_result(
    UFeelSpeechToTextResult* speech
)
{
    guardedVoid("ufeel_free_speech_to_text_result", [speech] -> void {
        if (speech == nullptr)
        {
            return;
        }
        clearSpeechPayload(*speech);
        delete speech;
    });
}

auto ufeel_poll_speech_utterance(
    UFeelProcessor* processor, UFeelSpeechUtterance* utterance
) -> int32_t
{
    return guarded(
        "ufeel_poll_speech_utterance",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, utterance] -> int32_t {
            if (utterance == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }
            clearUtterancePayload(*utterance);
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            std::optional<SpeechUtterance> event;
            const auto status = processor->processor->pollSpeechUtterance(event);
            if (status != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(status);
            }
            if (!event)
            {
                return UFEEL_STATUS_NO_SPEECH;
            }

            const auto filled = fillUtterance(*processor, *event, *utterance);
            if (filled != UFEEL_STATUS_OK)
            {
                clearUtterancePayload(*utterance);
            }
            return filled;
        }
    );
}

auto ufeel_create_speech_utterance() -> UFeelSpeechUtterance*
{
    return guarded(
        "ufeel_create_speech_utterance",
        static_cast<UFeelSpeechUtterance*>(nullptr),
        [] -> UFeelSpeechUtterance* { return new UFeelSpeechUtterance{}; }
    );
}

void ufeel_free_speech_utterance(
    UFeelSpeechUtterance* utterance
)
{
    guardedVoid("ufeel_free_speech_utterance", [utterance] -> void {
        if (utterance == nullptr)
        {
            return;
        }
        clearUtterancePayload(*utterance);
        delete utterance;
    });
}

auto ufeel_set_speech_endpointer(
    UFeelProcessor* processor, const UFeelSpeechEndpointer* endpointer
) -> int32_t
{
    return guardedFeature<Speech>(
        "ufeel_set_speech_endpointer",
        processor,
        endpointer != nullptr,
        [endpointer](ProcessorBackend& backend) -> int32_t {
            return toUFeelStatus(backend.setSpeechEndpointer(
                SpeechEndpointer{
                    .mode = endpointer->mode,
                    .startMaxSeconds = endpointer->startMaxSeconds,
                    .endSilenceSeconds = endpointer->endSilenceSeconds,
                    .maxSeconds = endpointer->maxSeconds,
                }
            ));
        }
    );
}

auto ufeel_is_speech_word_known(
    UFeelProcessor* processor, const char* utf8Word, int32_t* known
) -> int32_t
{
    if (known != nullptr)
    {
        *known = 0;
    }
    return guardedFeature<Speech>(
        "ufeel_is_speech_word_known",
        processor,
        isNonEmpty(utf8Word) && known != nullptr,
        [utf8Word, known](ProcessorBackend& backend) -> int32_t {
            bool isKnown = false;
            const auto status = backend.isSpeechWordKnown(utf8Word, isKnown);
            *known = isKnown ? 1 : 0;
            return toUFeelStatus(status);
        }
    );
}

auto ufeel_get_microphones_result(
    UFeelProcessor* processor, UFeelMicrophonesResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_microphones_result",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, result] -> int32_t {
            if (result == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }
            clearMicrophonesPayload(*result);
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            const auto updateStatus = processor->processor->updateMicrophones();
            if (updateStatus != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(updateStatus);
            }

            const auto& microphones = processor->processor->getMicrophones();
            if (microphones.empty())
            {
                return UFEEL_STATUS_OK;
            }
            if (microphones.size() > static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
            {
                return UFEEL_STATUS_INTERNAL_ERROR;
            }

            result->microphones = processor->allocator->allocateMicrophones(microphones.size());
            if (result->microphones == nullptr)
            {
                return UFEEL_STATUS_INTERNAL_ERROR;
            }
            result->count = static_cast<int32_t>(microphones.size());

            auto microphone = microphones.begin();
            for (auto& output : std::span(result->microphones, microphones.size()))
            {
                output.id = processor->allocator->duplicateString(microphone->id);
                output.name = processor->allocator->duplicateString(microphone->name);
                if (output.id == nullptr || output.name == nullptr)
                {
                    clearMicrophonesPayload(*result);
                    return UFEEL_STATUS_INTERNAL_ERROR;
                }
                output.isDefault = microphone->isDefault ? 1 : 0;
                ++microphone;
            }

            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_set_microphone(
    UFeelProcessor* processor, const char* utf8Id
) -> int32_t
{
    return guarded(
        "ufeel_set_microphone",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, utf8Id] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            return toUFeelStatus(
                processor->processor->selectMicrophone(utf8Id == nullptr ? "" : utf8Id)
            );
        }
    );
}

auto ufeel_get_microphones_changed(
    UFeelProcessor* processor, int32_t* changed
) -> int32_t
{
    return guarded(
        "ufeel_get_microphones_changed",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, changed] -> int32_t {
            if (changed == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }
            *changed = 0;
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            const auto status = processor->processor->updateMicrophonesChanged();
            if (status != DataProcessorStatus::Ok)
            {
                return toUFeelStatus(status);
            }

            *changed = processor->processor->getMicrophonesChanged() ? 1 : 0;
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_create_microphones_result() -> UFeelMicrophonesResult*
{
    return guarded(
        "ufeel_create_microphones_result",
        static_cast<UFeelMicrophonesResult*>(nullptr),
        [] -> UFeelMicrophonesResult* { return new UFeelMicrophonesResult{}; }
    );
}

void ufeel_free_microphones_result(
    UFeelMicrophonesResult* microphones
)
{
    guardedVoid("ufeel_free_microphones_result", [microphones] -> void {
        if (microphones == nullptr)
        {
            return;
        }
        clearMicrophonesPayload(*microphones);
        delete microphones;
    });
}
}
