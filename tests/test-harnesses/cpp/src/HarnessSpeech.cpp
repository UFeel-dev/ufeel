#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Text/Text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <raylib.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

auto splitPhrases(
    std::string_view text
) -> std::vector<std::string>
{
    constexpr std::string_view blanks = " \t";
    std::vector<std::string> phrases;
    std::size_t start = 0;
    while (start <= text.size())
    {
        const std::size_t end = std::min(text.find(',', start), text.size());
        std::string_view phrase = text.substr(start, end - start);
        phrase.remove_prefix(std::min(phrase.find_first_not_of(blanks), phrase.size()));
        phrase.remove_suffix(
            phrase.size() - std::min(phrase.find_last_not_of(blanks) + 1, phrase.size())
        );
        if (!phrase.empty())
        {
            phrases.emplace_back(phrase);
        }
        start = end + 1;
    }
    return phrases;
}

} // namespace

auto Harness::drawSpeechTab(
    Vector2 position, float width, bool interactive
) -> float
{
    const bool enabled = session_->isSpeechToTextEnabled();
    const std::array<ui::Item, 2> speech{
        ui::Heading{
            .text = "Speech",
            .action =
                ui::Action{
                    .label = enabled ? "Disable speech" : "Enable speech",
                    .enabled = interactive && !pendingSpeech_.valid(),
                    .onClick = [this, enabled]() -> void {
                        pendingSpeech_ = session_->setSpeechToTextEnabled(!enabled);
                    },
                },
        },
        ui::Paragraph{.text = ufeel::text::speechToText(snapshot_->speechToText)},
    };

    const bool editable = interactive && !pendingVocabulary_.valid();
    const std::array<ui::Item, 5> vocabulary{
        ui::Heading{.text = "Vocabulary", .action = std::nullopt},
        ui::Paragraph{
            .text = "Phrases separated by commas. Only they are recognized. Empty: free dictation.",
            .color = ui::color::mutedText,
        },
        ui::Field{
            .input = &vocabulary_,
            .placeholder = "open the door, turn on the light",
            .enabled = editable,
            .onSubmit = [this]() -> void { applyVocabulary(); },
        },
        ui::Buttons{{
            ui::Action{
                .label = "Apply",
                .enabled = editable,
                .onClick = [this]() -> void { applyVocabulary(); },
            },
            ui::Action{
                .label = "Clear",
                .enabled = editable,
                .onClick = [this]() -> void {
                    vocabulary_.text.clear();
                    applyVocabulary();
                },
            },
        }},
        ui::Paragraph{.text = vocabularyStatus_, .color = ui::color::mutedText},
    };

    const float height = ui::panel(position, width, speech) + ui::spacing;
    return height + ui::panel({.x = position.x, .y = position.y + height}, width, vocabulary);
}

void Harness::applyVocabulary()
{
    if (pendingVocabulary_.valid())
    {
        return;
    }
    std::vector<std::string> phrases = splitPhrases(vocabulary_.text);
    requestedPhrases_ = phrases.size();
    pendingVocabulary_ = session_->execute(
        [phrases = std::move(phrases)](ufeel::Processor& processor) -> std::vector<std::string> {
            std::vector<std::string> unknown;
            for (const std::string& phrase : phrases)
            {
                if (!processor.setSpeechVocabulary({phrase}))
                {
                    unknown.push_back(phrase);
                }
            }
            if (phrases.empty() || unknown.size() < phrases.size())
            {
                static_cast<void>(processor.setSpeechVocabulary(phrases));
            }
            return unknown;
        }
    );
}
