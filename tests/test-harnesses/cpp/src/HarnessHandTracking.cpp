#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Text/Text.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <raylib.h>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr float boneThickness = 3.0F;
constexpr float jointRadius = 4.0F;
constexpr float pinchJointRadius = 7.0F;
constexpr float pointerRadius = 16.0F;
constexpr unsigned char releasedPointerAlpha = 0x80;
constexpr std::size_t thumbTip = 4;
constexpr std::size_t indexTip = 8;
constexpr std::array<std::string_view, 5> fingerNames{"thumb", "index", "middle", "ring", "pinky"};
constexpr std::array<std::string_view, 5> swipeNames{"none", "left", "right", "up", "down"};

auto formatted(
    const char* format, float first, float second
) -> std::string
{
    std::array<char, 64> buffer{};
    static_cast<void>(std::snprintf(buffer.data(), buffer.size(), format, first, second));
    return buffer.data();
}

auto describe(
    const ufeel::Hand& hand
) -> std::vector<ui::Item>
{
    std::vector<ui::Item> lines{
        ui::Paragraph{
            .text = std::string(hand.handedness == ufeel::Handedness::Left ? "Left" : "Right") +
                    " hand #" + std::to_string(hand.id) +
                    formatted(" (%.2f), tracked %.1f s", hand.handednessScore, hand.trackedSeconds),
        },
        ui::Paragraph{
            .text = "Gesture: " + std::string(ufeel::text::handGesture(hand.gesture)) +
                    formatted(" %.2f", hand.gestureScore, 0.0F),
        },
        ui::Paragraph{
            .text = formatted("Pointer: %.2f, %.2f", hand.pointerX, hand.pointerY) +
                    formatted(" | speed %+.1f, %+.1f", hand.velocityX, hand.velocityY),
        },
        ui::Paragraph{
            .text = formatted("Pinch: %.2f", hand.pinchStrength, 0.0F) +
                    (hand.pinching ? " pinching" : "") + " | " + std::to_string(hand.pinchCount) +
                    " pinches",
        },
        ui::Paragraph{
            .text =
                "Swipe: " + std::string(swipeNames.at(static_cast<std::size_t>(hand.lastSwipe))) +
                " | " + std::to_string(hand.swipeCount) + " swipes",
        },
    };
    for (std::size_t finger = 0; finger < fingerNames.size(); ++finger)
    {
        const auto flag = static_cast<ufeel::HandFingers>(1U << finger);
        lines.emplace_back(
            ui::Paragraph{
                .text = std::string(fingerNames.at(finger)) +
                        formatted(": %.2f", hand.fingerCurl.at(finger), 0.0F) +
                        (ufeel::hasAny(hand.extendedFingers, flag) ? " extended" : ""),
            }
        );
    }
    const std::string_view placement = ufeel::text::handPlacement(hand.feedback);
    lines.emplace_back(
        ui::Paragraph{
            .text = placement.empty() ? "Well placed" : std::string(placement),
            .color = ui::color::mutedText,
        }
    );
    return lines;
}

} // namespace

auto Harness::drawHandTrackingTab(
    Vector2 position, float width, bool interactive
) -> float
{
    const ufeel::HandTrackingResult& result = snapshot_->handTracking;
    float height = 0.0F;
    if (!result.isValid())
    {
        const std::array<ui::Item, 2> empty{
            ui::Heading{.text = "Hand tracking", .action = std::nullopt},
            ui::Paragraph{.text = ufeel::text::handTracking(result)},
        };
        height = ui::panel(position, width, empty) + ui::spacing;
    }
    for (const auto& hand : result.hands)
    {
        std::vector<ui::Item> items{ui::Heading{.text = "Hand tracking", .action = std::nullopt}};
        for (auto& line : describe(hand))
        {
            items.push_back(std::move(line));
        }
        height +=
            ui::panel({.x = position.x, .y = position.y + height}, width, items) + ui::spacing;
    }

    const std::array<ui::Item, 3> settings{
        ui::Heading{.text = "Max hands", .action = std::nullopt},
        ui::Choice{
            .labels = {"1", "2"},
            .selected = maxHands_ - 1,
            .enabled = interactive && !pendingMaxHands_.valid(),
            .onSelect = [this](std::size_t index) -> void { setMaxHands(index + 1); },
        },
        ui::Paragraph{
            .text = "The circle follows the hand tracked the longest, solid while pinching.",
            .color = ui::color::mutedText,
        },
    };
    return height + ui::panel({.x = position.x, .y = position.y + height}, width, settings);
}

void Harness::setMaxHands(
    std::size_t count
)
{
    if (pendingMaxHands_.valid() || count == maxHands_)
    {
        return;
    }
    maxHands_ = count;
    pendingMaxHands_ = session_->execute([count](ufeel::Processor& processor) -> void {
        processor.setHandTrackingMaxHands(static_cast<int>(count));
    });
}

void Harness::drawHands(
    Rectangle frame
) const
{
    for (const auto& hand : snapshot_->handTracking.hands)
    {
        const auto at = [&](std::size_t index) -> Vector2 {
            const ufeel::HandPoint& point = hand.landmarks.at(index);
            return {
                .x = frame.x + ((1.0F - point.x) * frame.width),
                .y = frame.y + (point.y * frame.height)};
        };
        for (const auto& [from, to] : ufeel::handBones)
        {
            DrawLineEx(at(from), at(to), boneThickness, ui::color::faceOutline);
        }
        for (std::size_t index = 0; index < ufeel::handLandmarkCount; ++index)
        {
            const bool pinchTip = hand.pinching && (index == thumbTip || index == indexTip);
            DrawCircleV(
                at(index),
                pinchTip ? pinchJointRadius : jointRadius,
                pinchTip ? ui::color::gazeMarker : ui::color::lightText
            );
        }
    }
}

void Harness::drawHandPointer() const
{
    const auto& hands = snapshot_->handTracking.hands;
    if (hands.empty())
    {
        return;
    }
    const ufeel::Hand& hand = hands.front();
    Color fill = ui::color::faceOutline;
    fill.a = hand.pinching ? fill.a : releasedPointerAlpha;
    ui::marker(
        {
            .x = hand.pointerX * static_cast<float>(GetScreenWidth()),
            .y = hand.pointerY * static_cast<float>(GetScreenHeight()),
        },
        pointerRadius,
        fill,
        ui::color::text
    );
}
