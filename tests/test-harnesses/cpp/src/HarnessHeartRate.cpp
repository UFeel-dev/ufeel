#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Text/Text.hpp"

#include <array>
#include <cmath>
#include <optional>
#include <raylib.h>
#include <string>

namespace
{

auto variabilityText(
    const ufeel::HeartRateResult& heartRate
) -> std::string
{
    if (!heartRate.variabilityMilliseconds)
    {
        return "Variability: none";
    }
    return "Variability (RMSSD): " +
           std::to_string(std::lround(*heartRate.variabilityMilliseconds)) + " ms";
}

} // namespace

auto Harness::drawHeartRateTab(
    Vector2 position, float width, bool interactive
) -> float
{
    const std::array<ui::Item, 4> results{
        ui::Heading{.text = "Heart rate", .action = std::nullopt},
        ui::Paragraph{.text = "BPM: " + ufeel::text::heartRate(snapshot_->heartRate)},
        ui::Paragraph{.text = variabilityText(snapshot_->heartRate)},
        ui::Paragraph{
            .text = "From a Bluetooth strap or watch paired in the system settings, the "
                    "ufeel-watch app or a local sensor. Variability needs a Bluetooth source.",
            .color = ui::color::mutedText,
        },
    };

    const bool editable = interactive && !pendingPairingCode_.valid();
    const std::array<ui::Item, 5> pairing{
        ui::Heading{.text = "Watch pairing code", .action = std::nullopt},
        ui::Paragraph{
            .text = "The code shown in the ufeel-watch app. Empty: every watch is accepted.",
            .color = ui::color::mutedText,
        },
        ui::Field{
            .input = &pairingCode_,
            .placeholder = "4821",
            .enabled = editable,
            .onSubmit = [this]() -> void { applyPairingCode(); },
        },
        ui::Buttons{{
            ui::Action{
                .label = "Apply",
                .enabled = editable,
                .onClick = [this]() -> void { applyPairingCode(); },
            },
            ui::Action{
                .label = "Clear",
                .enabled = editable,
                .onClick = [this]() -> void {
                    pairingCode_.text.clear();
                    applyPairingCode();
                },
            },
        }},
        ui::Paragraph{.text = pairingStatus_, .color = ui::color::mutedText},
    };

    const float height = ui::panel(position, width, results) + ui::spacing;
    return height + ui::panel({.x = position.x, .y = position.y + height}, width, pairing);
}

void Harness::applyPairingCode()
{
    if (pendingPairingCode_.valid())
    {
        return;
    }
    if (pairingCode_.text.find(':') != std::string::npos)
    {
        pairingStatus_ = "A code has no ':'";
        return;
    }
    requestedPairingCode_ = pairingCode_.text;
    pendingPairingCode_ =
        session_->execute([code = pairingCode_.text](ufeel::Processor& processor) -> void {
            processor.setHeartRatePairingCode(code);
        });
}
