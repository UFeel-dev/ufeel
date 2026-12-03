#include "TestHarness/Ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <raylib.h>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace ui
{

namespace
{

constexpr float defaultFontSize = 10.0F;
constexpr float cornerRadius = 10.0F;
constexpr float controlRadius = 4.0F;
constexpr int cornerSegments = 8;
constexpr float itemInset = 8.0F;
constexpr float segmentGap = 4.0F;
constexpr float buttonPadding = 24.0F;
constexpr float rowHeight = 32.0F;
constexpr float minimumThumbHeight = 32.0F;
constexpr float scrollbarGrab = 6.0F;
constexpr int firstPrintable = 32;

template <typename... Visitors>
struct Overloaded : Visitors... // NOLINT(misc-multiple-inheritance): std::visit overload set
{
    using Visitors::operator()...;
};

auto scrollbarDragged() -> bool&
{
    static bool dragged = false;
    return dragged;
}

auto focusedInput() -> TextInput*&
{
    static TextInput* focused = nullptr;
    return focused;
}

auto activeClip() -> std::optional<Rectangle>&
{
    static std::optional<Rectangle> clip;
    return clip;
}

auto isPointerOver(
    Rectangle bounds
) -> bool
{
    const Vector2 pointer = GetMousePosition();
    const auto& clip = activeClip();
    return CheckCollisionPointRec(pointer, bounds) &&
           (!clip || CheckCollisionPointRec(pointer, *clip));
}

auto spacingFor(
    float size
) -> float
{
    return size / defaultFontSize;
}

auto measureAt(
    std::string_view text, float size
) -> float
{
    return MeasureTextEx(GetFontDefault(), std::string(text).c_str(), size, spacingFor(size)).x;
}

void draw(
    std::string_view text, Vector2 position, float size, Color color
)
{
    DrawTextEx(
        GetFontDefault(), std::string(text).c_str(), position, size, spacingFor(size), color
    );
}

auto roundness(
    Rectangle bounds, float radius
) -> float
{
    const float shortest = std::min(bounds.width, bounds.height);
    return shortest <= 0.0F ? 0.0F : std::min(1.0F, 2.0F * radius / shortest);
}

void appendWrapped(
    std::string_view paragraph, float width, std::vector<std::string>& lines
)
{
    std::string line;
    std::size_t start = 0;
    while (start <= paragraph.size())
    {
        const std::size_t end = std::min(paragraph.find(' ', start), paragraph.size());
        const std::string_view word = paragraph.substr(start, end - start);
        std::string candidate = line.empty() ? std::string(word) : line + " " + std::string(word);

        if (!line.empty() && measure(candidate) > width)
        {
            lines.push_back(std::move(line));
            line = std::string(word);
        }
        else
        {
            line = std::move(candidate);
        }
        start = end + 1;
    }
    lines.push_back(std::move(line));
}

auto wrap(
    std::string_view text, float width
) -> std::vector<std::string>
{
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= text.size())
    {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        appendWrapped(text.substr(start, end - start), width, lines);
        start = end + 1;
    }
    return lines;
}

void popCodepoint(
    std::string& text
)
{
    constexpr unsigned char continuationMask = 0xC0;
    constexpr unsigned char continuationByte = 0x80;
    while (!text.empty() &&
           (static_cast<unsigned char>(text.back()) & continuationMask) == continuationByte)
    {
        text.pop_back();
    }
    if (!text.empty())
    {
        text.pop_back();
    }
}

auto ellipsize(
    std::string_view text, float width
) -> std::string
{
    std::string fitted(text);
    if (measure(fitted) <= width)
    {
        return fitted;
    }

    while (!fitted.empty() && measure(fitted + "...") > width)
    {
        popCodepoint(fitted);
    }
    return fitted + "...";
}

void appendCodepoint(
    TextInput& input, int codepoint
)
{
    if (codepoint < firstPrintable)
    {
        return;
    }
    int size = 0;
    const char* bytes = CodepointToUTF8(codepoint, &size);
    if (input.text.size() + static_cast<std::size_t>(size) <= input.maxBytes)
    {
        input.text.append(bytes, static_cast<std::size_t>(size));
    }
}

void appendText(
    TextInput& input, const char* text
)
{
    while (text != nullptr && *text != '\0')
    {
        int size = 0;
        appendCodepoint(input, GetCodepointNext(text, &size));
        text += std::max(size, 1);
    }
}

auto tail(
    std::string_view text, float width
) -> std::string
{
    std::string fitted(text);
    while (!fitted.empty() && measure(fitted) > width)
    {
        int size = 0;
        GetCodepointNext(fitted.c_str(), &size);
        fitted.erase(0, static_cast<std::size_t>(std::max(size, 1)));
    }
    return fitted;
}

auto buttonWidth(
    std::string_view label
) -> float
{
    return measure(label) + buttonPadding;
}

auto buttonRows(
    const std::vector<Action>& actions, float width
) -> std::vector<std::vector<const Action*>>
{
    std::vector<std::vector<const Action*>> rows;
    float x = 0.0F;
    for (const Action& action : actions)
    {
        const float actionWidth = buttonWidth(action.label);
        if (rows.empty() || (x > 0.0F && x + actionWidth > width))
        {
            rows.emplace_back();
            x = 0.0F;
        }
        rows.back().push_back(&action);
        x += actionWidth + spacing;
    }
    return rows;
}

auto rowsHeight(
    std::size_t rows
) -> float
{
    if (rows == 0)
    {
        return 0.0F;
    }
    return (static_cast<float>(rows) * controlHeight) + (static_cast<float>(rows - 1) * spacing);
}

auto segmentWidths(
    std::span<const std::string_view> labels, float width
) -> std::vector<float>
{
    const auto count = static_cast<float>(labels.size());
    const float available = width - ((count - 1.0F) * segmentGap);
    const float equal = available / count;
    float natural = 0.0F;
    bool fits = true;
    for (const std::string_view label : labels)
    {
        natural += buttonWidth(label);
        fits = fits && buttonWidth(label) <= equal;
    }

    std::vector<float> widths;
    const float extra = (available - natural) / count;
    for (const std::string_view label : labels)
    {
        widths.push_back(fits ? equal : buttonWidth(label) + extra);
    }
    return widths;
}

auto centeredIn(
    Rectangle bounds, float width, float height
) -> Vector2
{
    return {
        .x = bounds.x + ((bounds.width - width) / 2.0F),
        .y = bounds.y + ((bounds.height - height) / 2.0F),
    };
}

void drawControl(
    Rectangle bounds, std::string_view label, bool pressed, bool hovered, bool enabled
)
{
    Color fill = color::button;
    Color outline = color::border;
    if (pressed)
    {
        fill = color::buttonPressed;
        outline = color::borderPressed;
    }
    else if (hovered)
    {
        fill = color::buttonHover;
        outline = color::borderHover;
    }

    const float corner = roundness(bounds, controlRadius);
    DrawRectangleRounded(bounds, corner, cornerSegments, fill);
    DrawRectangleRoundedLinesEx(bounds, corner, cornerSegments, 1.0F, outline);
    draw(
        label,
        centeredIn(bounds, measure(label), fontSize),
        fontSize,
        enabled ? color::text : color::mutedText
    );
}

} // namespace

Window::Window(
    int width, int height, const char* title
)
{
    constexpr int minimumWidth = 900;
    constexpr int minimumHeight = 600;
    constexpr int framesPerSecond = 60;

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(
        static_cast<unsigned int>(FLAG_WINDOW_RESIZABLE) |
        static_cast<unsigned int>(FLAG_VSYNC_HINT) | static_cast<unsigned int>(FLAG_MSAA_4X_HINT)
    );
    InitWindow(width, height, title);
    if (!IsWindowReady())
    {
        throw std::runtime_error("Cannot open a window, check that a display is available.");
    }

    SetWindowMinSize(minimumWidth, minimumHeight);
    SetExitKey(KEY_NULL);
    SetTargetFPS(framesPerSecond);
}

Window::~Window()
{
    CloseWindow();
}

Clip::Clip(
    Rectangle bounds
)
{
    BeginScissorMode(
        static_cast<int>(bounds.x),
        static_cast<int>(bounds.y),
        static_cast<int>(bounds.width),
        static_cast<int>(bounds.height)
    );
    activeClip() = bounds;
}

Clip::~Clip()
{
    EndScissorMode();
    activeClip().reset();
}

auto measure(
    std::string_view text
) -> float
{
    return measureAt(text, fontSize);
}

auto textHeight(
    std::string_view text, float width
) -> float
{
    return static_cast<float>(wrap(text, width).size()) * lineHeight;
}

auto text(
    std::string_view text, Vector2 position, float width, Color color
) -> float
{
    const auto lines = wrap(text, width);
    for (std::size_t index = 0; index < lines.size(); ++index)
    {
        draw(
            lines.at(index),
            {.x = position.x, .y = position.y + (static_cast<float>(index) * lineHeight)},
            fontSize,
            color
        );
    }
    return static_cast<float>(lines.size()) * lineHeight;
}

void title(
    std::string_view text, Vector2 position, Color color
)
{
    draw(text, position, fontSize, color);
    draw(text, {.x = position.x + 1.0F, .y = position.y}, fontSize, color);
}

void centeredText(
    std::string_view text, float y, float size, Color color
)
{
    centeredText(
        text,
        {.x = 0.0F, .y = 0.0F, .width = static_cast<float>(GetScreenWidth()), .height = 0.0F},
        y,
        size,
        color
    );
}

void centeredText(
    std::string_view text, Rectangle bounds, float y, float size, Color color
)
{
    const float x = bounds.x + ((bounds.width - measureAt(text, size)) / 2.0F);
    draw(text, {.x = x, .y = y}, size, color);
}

void card(
    Rectangle bounds, Color color
)
{
    DrawRectangleRounded(bounds, roundness(bounds, cornerRadius), cornerSegments, color);
}

auto scrollbar(
    Rectangle track, float scroll, float contentHeight, bool enabled
) -> float
{
    bool& dragged = scrollbarDragged();
    const float range = contentHeight - track.height;
    if (range <= 0.0F)
    {
        dragged = false;
        return 0.0F;
    }

    const float thumbHeight =
        std::max(minimumThumbHeight, track.height * track.height / contentHeight);
    const float travel = track.height - thumbHeight;
    const Vector2 pointer = GetMousePosition();
    const bool hovered = enabled && CheckCollisionPointRec(
                                        pointer,
                                        {.x = track.x - scrollbarGrab,
                                         .y = track.y,
                                         .width = track.width + (2.0F * scrollbarGrab),
                                         .height = track.height}
                                    );
    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        dragged = true;
    }
    if (!enabled || !IsMouseButtonDown(MOUSE_BUTTON_LEFT))
    {
        dragged = false;
    }
    if (dragged)
    {
        scroll = (pointer.y - track.y - (thumbHeight / 2.0F)) / travel * range;
    }
    scroll = std::clamp(scroll, 0.0F, range);

    const Rectangle thumb{
        .x = track.x,
        .y = track.y + (scroll / range * travel),
        .width = track.width,
        .height = thumbHeight,
    };
    DrawRectangleRounded(
        thumb, 1.0F, cornerSegments, dragged || hovered ? color::borderPressed : color::border
    );
    return scroll;
}

auto textCard(
    std::string_view title, std::span<const Paragraph> paragraphs, Vector2 position, float width
) -> float
{
    const float innerWidth = width - (2.0F * padding);
    float height = (2.0F * padding) + lineHeight;
    for (const Paragraph& paragraph : paragraphs)
    {
        height += spacing + textHeight(paragraph.text, innerWidth);
    }

    card({.x = position.x, .y = position.y, .width = width, .height = height});
    float y = position.y + padding;
    ui::title(title, {.x = position.x + padding, .y = y});
    y += lineHeight;
    for (const Paragraph& paragraph : paragraphs)
    {
        y += spacing;
        y += text(paragraph.text, {.x = position.x + padding, .y = y}, innerWidth, paragraph.color);
    }
    return height;
}

void marker(
    Vector2 center, float radius, Color fill, Color stroke
)
{
    constexpr float strokeWidth = 3.0F;
    DrawCircleV(center, radius, stroke);
    DrawCircleV(center, radius - strokeWidth, fill);
}

void progressBar(
    Rectangle bounds, float fraction, Color fill
)
{
    card(bounds, color::button);
    card(
        {.x = bounds.x,
         .y = bounds.y,
         .width = bounds.width * std::clamp(fraction, 0.0F, 1.0F),
         .height = bounds.height},
        fill
    );
}

auto button(
    Rectangle bounds, std::string_view label, bool enabled
) -> bool
{
    const bool hovered = enabled && isPointerOver(bounds);
    drawControl(bounds, label, hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT), hovered, enabled);
    return hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

auto segmented(
    Rectangle bounds, std::span<const std::string_view> labels, std::size_t selected, bool enabled
) -> std::optional<std::size_t>
{
    const std::vector<float> widths = segmentWidths(labels, bounds.width);

    std::optional<std::size_t> clicked;
    std::size_t index = 0;
    float x = bounds.x;
    for (const std::string_view label : labels)
    {
        const Rectangle segment{
            .x = x,
            .y = bounds.y,
            .width = widths.at(index),
            .height = bounds.height,
        };
        x += segment.width + segmentGap;
        const bool hovered = enabled && isPointerOver(segment);
        drawControl(segment, label, index == selected, hovered, enabled);
        if (hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        {
            clicked = index;
        }
        ++index;
    }
    return clicked;
}

auto listItem(
    Rectangle bounds, std::string_view label, bool selected, bool enabled
) -> bool
{
    const bool hovered = enabled && isPointerOver(bounds);
    if (selected || hovered)
    {
        DrawRectangleRounded(
            bounds,
            roundness(bounds, controlRadius),
            cornerSegments,
            selected ? color::buttonHover : color::rowHover
        );
    }

    draw(
        ellipsize(label, bounds.width - (2.0F * itemInset)),
        {.x = bounds.x + itemInset, .y = centeredIn(bounds, 0.0F, fontSize).y},
        fontSize,
        color::text
    );

    return hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

auto tabs(
    Rectangle bounds, std::span<const std::string_view> labels, std::size_t selected, bool enabled
) -> std::optional<std::size_t>
{
    float total = static_cast<float>(labels.size() - 1) * segmentGap;
    for (const std::string_view label : labels)
    {
        total += buttonWidth(label);
    }

    std::optional<std::size_t> clicked;
    float x = bounds.x + bounds.width - total;
    std::size_t index = 0;
    for (const std::string_view label : labels)
    {
        const Rectangle tab{
            .x = x, .y = bounds.y, .width = buttonWidth(label), .height = bounds.height};
        const bool hovered = enabled && isPointerOver(tab);
        drawControl(tab, label, index == selected, hovered, enabled);
        if (hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        {
            clicked = index;
        }
        x += tab.width + segmentGap;
        ++index;
    }
    return clicked;
}

auto textField(
    Rectangle bounds, TextInput& input, std::string_view placeholder, bool enabled
) -> bool
{
    TextInput*& focused = focusedInput();
    const bool hovered = enabled && isPointerOver(bounds);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (hovered)
        {
            focused = &input;
        }
        else if (focused == &input)
        {
            focused = nullptr;
        }
    }
    if (!enabled && focused == &input)
    {
        focused = nullptr;
    }

    const bool active = focused == &input;
    bool submitted = false;
    if (active)
    {
        for (int codepoint = GetCharPressed(); codepoint != 0; codepoint = GetCharPressed())
        {
            appendCodepoint(input, codepoint);
        }
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V))
        {
            appendText(input, GetClipboardText());
        }
        if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))
        {
            popCodepoint(input.text);
        }
        submitted = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    }

    const float corner = roundness(bounds, controlRadius);
    DrawRectangleRounded(bounds, corner, cornerSegments, color::card);
    Color outline = color::border;
    if (active)
    {
        outline = color::focus;
    }
    else if (hovered)
    {
        outline = color::borderHover;
    }
    DrawRectangleRoundedLinesEx(bounds, corner, cornerSegments, active ? 2.0F : 1.0F, outline);

    const Vector2 position{.x = bounds.x + itemInset, .y = centeredIn(bounds, 0.0F, fontSize).y};
    const float width = bounds.width - (2.0F * itemInset);
    if (input.text.empty() && !active)
    {
        draw(ellipsize(placeholder, width), position, fontSize, color::mutedText);
        return submitted;
    }

    const bool caretShown = active && std::fmod(GetTime(), 1.0) < 0.5;
    const std::string shown = tail(input.text, width - measure("|"));
    draw(
        caretShown ? shown + "|" : shown,
        position,
        fontSize,
        enabled ? color::text : color::mutedText
    );
    return submitted;
}

auto hasTextFocus() -> bool
{
    return focusedInput() != nullptr;
}

void clearTextFocus()
{
    focusedInput() = nullptr;
}

auto panel(
    Vector2 position, float width, std::span<const Item> items
) -> float
{
    const float innerWidth = width - (2.0F * padding);
    const auto itemHeight = [innerWidth](const Item& item) -> float {
        return std::visit(
            Overloaded{
                [](const Heading& heading) -> float {
                    return heading.action ? controlHeight : lineHeight;
                },
                [innerWidth](const Paragraph& paragraph) -> float {
                    return textHeight(paragraph.text, innerWidth);
                },
                [innerWidth](const Buttons& buttons) -> float {
                    return rowsHeight(buttonRows(buttons.actions, innerWidth).size());
                },
                [](const Choice&) -> float { return controlHeight; },
                [](const List& list) -> float {
                    return static_cast<float>(list.labels.size()) * rowHeight;
                },
                [](const Field&) -> float { return controlHeight; },
            },
            item
        );
    };

    float height = (2.0F * padding) - spacing;
    for (const Item& item : items)
    {
        height += itemHeight(item) + spacing;
    }
    card({.x = position.x, .y = position.y, .width = width, .height = height});

    const float left = position.x + padding;
    float y = position.y + padding;
    for (const Item& item : items)
    {
        const float itemTop = y;
        std::visit(
            Overloaded{
                [&](const Heading& heading) -> void {
                    const float textY =
                        heading.action ? itemTop + ((controlHeight - lineHeight) / 2.0F) : itemTop;
                    title(heading.text, {.x = left, .y = textY});
                    if (!heading.action)
                    {
                        return;
                    }
                    const Action& action = *heading.action;
                    const float actionWidth = buttonWidth(action.label);
                    if (button(
                            {.x = left + innerWidth - actionWidth,
                             .y = itemTop,
                             .width = actionWidth,
                             .height = controlHeight},
                            action.label,
                            action.enabled
                        ) &&
                        action.onClick)
                    {
                        action.onClick();
                    }
                },
                [&](const Paragraph& paragraph) -> void {
                    text(paragraph.text, {.x = left, .y = itemTop}, innerWidth, paragraph.color);
                },
                [&](const Buttons& buttons) -> void {
                    float rowY = itemTop;
                    for (const auto& row : buttonRows(buttons.actions, innerWidth))
                    {
                        float x = left;
                        for (const Action* action : row)
                        {
                            const float actionWidth = buttonWidth(action->label);
                            if (button(
                                    {.x = x,
                                     .y = rowY,
                                     .width = actionWidth,
                                     .height = controlHeight},
                                    action->label,
                                    action->enabled
                                ) &&
                                action->onClick)
                            {
                                action->onClick();
                            }
                            x += actionWidth + spacing;
                        }
                        rowY += controlHeight + spacing;
                    }
                },
                [&](const Choice& choice) -> void {
                    const std::vector<std::string_view> labels(
                        choice.labels.begin(), choice.labels.end()
                    );
                    const auto chosen = segmented(
                        {.x = left, .y = itemTop, .width = innerWidth, .height = controlHeight},
                        labels,
                        choice.selected,
                        choice.enabled
                    );
                    if (chosen && *chosen != choice.selected && choice.onSelect)
                    {
                        choice.onSelect(*chosen);
                    }
                },
                [&](const List& list) -> void {
                    float rowY = itemTop;
                    for (std::size_t index = 0; index < list.labels.size(); ++index)
                    {
                        const bool selected = list.selected == index;
                        if (listItem(
                                {.x = left, .y = rowY, .width = innerWidth, .height = rowHeight},
                                list.labels.at(index),
                                selected,
                                list.enabled
                            ) &&
                            !selected && list.onSelect)
                        {
                            list.onSelect(index);
                        }
                        rowY += rowHeight;
                    }
                },
                [&](const Field& field) -> void {
                    if (textField(
                            {.x = left, .y = itemTop, .width = innerWidth, .height = controlHeight},
                            *field.input,
                            field.placeholder,
                            field.enabled
                        ) &&
                        field.onSubmit)
                    {
                        field.onSubmit();
                    }
                },
            },
            item
        );
        y += itemHeight(item) + spacing;
    }
    return height;
}

} // namespace ui
