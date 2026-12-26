#include "TestHarness/Harness.hpp"
#include "TestHarness/Ui.hpp"
#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Text/Text.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <raylib.h>
#include <string>
#include <string_view>
#include <vector>

namespace
{

constexpr float boneThickness = 4.0F;
constexpr float jointRadius = 5.0F;
constexpr float visible = 0.5F;
constexpr std::size_t firstBodyJoint = 11;

auto formatted(
    const char* format, float first, float second
) -> std::string
{
    std::array<char, 64> buffer{};
    static_cast<void>(std::snprintf(buffer.data(), buffer.size(), format, first, second));
    return buffer.data();
}

auto describe(
    std::string_view side, const ufeel::BodyArm& arm
) -> ui::Paragraph
{
    return {
        .text = std::string(side) +
                formatted(" arm: %.0f deg, bend %.0f deg", arm.angle, arm.bend) +
                formatted(", visible %.2f", arm.visibility, 0.0F)};
}

} // namespace

auto Harness::drawBodyTrackingTab(
    Vector2 position, float width
) const -> float
{
    const ufeel::BodyTrackingResult& result = snapshot_->bodyTracking;
    std::vector<ui::Item> items{ui::Heading{.text = "Body tracking", .action = std::nullopt}};
    if (!result.isValid())
    {
        items.emplace_back(ui::Paragraph{.text = ufeel::text::bodyTracking(result)});
        return ui::panel(position, width, items);
    }

    const ufeel::Body& body = result.body;
    items.emplace_back(
        ui::Paragraph{
            .text = formatted("Presence %.2f, tracked %.1f s", body.presence, body.trackedSeconds)}
    );
    items.emplace_back(describe("Left", body.leftArm));
    items.emplace_back(describe("Right", body.rightArm));
    items.emplace_back(
        ui::Paragraph{
            .text = formatted("Shoulders: %.2f, %.2f", body.positionX, body.positionY) +
                    formatted(" | lean %+.0f deg", body.lean, 0.0F)}
    );
    const std::string_view placement = ufeel::text::bodyPlacement(body.feedback);
    items.emplace_back(
        ui::Paragraph{
            .text = placement.empty() ? "Well placed" : std::string(placement),
            .color = ui::color::mutedText,
        }
    );
    return ui::panel(position, width, items);
}

void Harness::drawBody(
    Rectangle frame
) const
{
    const ufeel::BodyTrackingResult& result = snapshot_->bodyTracking;
    if (!result.isValid())
    {
        return;
    }
    const auto& landmarks = result.body.landmarks;
    const auto at = [&](std::size_t index) -> Vector2 {
        return {
            .x = frame.x + ((1.0F - landmarks.at(index).x) * frame.width),
            .y = frame.y + (landmarks.at(index).y * frame.height)};
    };
    for (const auto& [from, to] : ufeel::bodyBones)
    {
        if (landmarks.at(from).visibility >= visible && landmarks.at(to).visibility >= visible)
        {
            DrawLineEx(at(from), at(to), boneThickness, ui::color::faceOutline);
        }
    }
    for (std::size_t index = firstBodyJoint; index < ufeel::bodyLandmarkCount; ++index)
    {
        if (landmarks.at(index).visibility >= visible)
        {
            DrawCircleV(at(index), jointRadius, ui::color::lightText);
        }
    }
}
