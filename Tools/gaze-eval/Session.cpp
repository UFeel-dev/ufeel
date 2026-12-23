#include "Session.hpp"

#include "Recording.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace
{

constexpr double PROMPT_TIME = 3.0;
constexpr double CALIBRATION_TIME = 2.6;
constexpr double FIXATION_TIME = 2.0;
constexpr double SWEEP_TIME = 8.0;
constexpr double PURSUIT_TIME = 20.0;
constexpr double BLINK_CUE_TIME = 1.0;
constexpr double WINK_TIME = 1.0;
constexpr double HOLD_TIME = 2.5;
constexpr double MENU_TIME = 15.0;
constexpr double SPEECH_TIME = 12.0;
constexpr double SMILE_TIME = 5.0;

[[nodiscard]] auto screenCenter() -> cv::Point2d
{
    return {0.5, 0.5};
}

[[nodiscard]] auto calibrationTargets() -> std::array<cv::Point2d, 9>
{
    return {
        {{0.5, 0.5},
         {0.1, 0.1},
         {0.1, 0.9},
         {0.9, 0.1},
         {0.9, 0.9},
         {0.1, 0.5},
         {0.5, 0.1},
         {0.9, 0.5},
         {0.5, 0.9}}};
}

class GestureScript
{
public:

    void instruct(
        const std::string& text
    )
    {
        add(PHASE_PAUSE, screenCenter(), 0.0, Display::Instruction, text);
    }

    void show(
        const std::string& phase,
        double duration,
        Display display,
        std::span<const cv::Point2d> targets
    )
    {
        for (auto const& target : targets)
        {
            add(phase, target, duration, display);
        }
    }

    void cue(
        const std::string& phase, double duration, int count
    )
    {
        add(phase + REST_SUFFIX, screenCenter(), REST_TIME, Display::Rest);
        for (int index = 0; index < count; ++index)
        {
            add(phase, screenCenter(), duration, Display::Ring);
            add(phase + REST_SUFFIX, screenCenter(), REST_TIME, Display::Rest);
        }
    }

    void cueAt(
        const std::string& phase, double duration, std::span<const cv::Point2d> targets
    )
    {
        for (auto const& target : targets)
        {
            add(phase + REST_SUFFIX, target, REST_TIME, Display::Dot);
            add(phase, target, duration, Display::Ring);
            add(phase + REST_SUFFIX, target, REST_TIME * 0.5, Display::Rest);
        }
    }

    [[nodiscard]] auto steps() && -> std::vector<Step>
    {
        return std::move(steps_);
    }

private:

    static constexpr auto REST_SUFFIX = "-rest";
    static constexpr double REST_TIME = 1.8;

    void add(
        const std::string& phase,
        cv::Point2d target,
        double duration,
        Display display,
        const std::string& prompt = {}
    )
    {
        steps_.push_back(
            {.phase = phase,
             .target = target,
             .duration = duration,
             .prompt = prompt,
             .display = display}
        );
    }

    std::vector<Step> steps_;
};

} // namespace

auto gazeSession() -> std::vector<Step>
{
    auto const center = screenCenter();
    std::vector<Step> steps;
    auto const prompt = [&](const char* text) -> void {
        steps.push_back(
            {.phase = PHASE_PAUSE, .target = center, .duration = PROMPT_TIME, .prompt = text}
        );
    };
    auto const fixate =
        [&](const char* phase, double duration, std::span<const cv::Point2d> targets) -> void {
        for (auto const& target : targets)
        {
            steps.push_back({.phase = phase, .target = target, .duration = duration, .prompt = ""});
        }
    };

    const std::array<cv::Point2d, 13> check{
        {{0.8, 0.2},
         {0.2, 0.5},
         {0.5, 0.8},
         {0.95, 0.95},
         {0.5, 0.5},
         {0.2, 0.2},
         {0.8, 0.8},
         {0.05, 0.95},
         {0.5, 0.2},
         {0.8, 0.5},
         {0.05, 0.05},
         {0.2, 0.8},
         {0.95, 0.05}}};
    const std::array<cv::Point2d, 5> moved{
        {{0.5, 0.5}, {0.2, 0.2}, {0.8, 0.8}, {0.2, 0.8}, {0.8, 0.2}}};

    prompt("Look at the dot");
    fixate(PHASE_CALIBRATE, CALIBRATION_TIME, calibrationTargets());
    prompt("Turn your head slowly, eyes on the dot");
    steps.push_back({.phase = PHASE_SWEEP, .target = center, .duration = SWEEP_TIME, .prompt = ""});
    prompt("Head straight");
    fixate("check", FIXATION_TIME, check);
    for (auto const& [phase, text] : std::array<std::pair<const char*, const char*>, 6>{
             {{"left", "Keep your head turned left"},
              {"right", "Keep your head turned right"},
              {"up", "Keep your head tilted up"},
              {"down", "Keep your head tilted down"},
              {"closer", "Move closer"},
              {"further", "Move back"}}})
    {
        prompt(text);
        fixate(phase, FIXATION_TIME, moved);
    }
    prompt("Sit normally, follow the dot");
    steps.push_back(
        {.phase = PHASE_PURSUIT, .target = center, .duration = PURSUIT_TIME, .prompt = ""}
    );
    return steps;
}

auto gestureSession() -> std::vector<Step>
{
    const std::array<cv::Point2d, 6> aimed{
        {{0.2, 0.3}, {0.8, 0.7}, {0.5, 0.85}, {0.8, 0.2}, {0.2, 0.75}, {0.5, 0.5}}};
    const std::array<cv::Point2d, 6> buttons{
        {{0.5, 0.85}, {0.12, 0.12}, {0.8, 0.5}, {0.2, 0.5}, {0.88, 0.12}, {0.5, 0.2}}};
    const std::array<cv::Point2d, 1> center{screenCenter()};

    GestureScript script;
    script.instruct("Look at each dot, blink normally");
    script.show(PHASE_CALIBRATE, CALIBRATION_TIME, Display::Dot, calibrationTargets());
    script.instruct("Blink once at each ring");
    script.cue("blink", BLINK_CUE_TIME, 8);
    script.instruct("Blink twice at each ring");
    script.cue("double-blink", BLINK_CUE_TIME, 6);
    script.instruct("Blink three times at each ring");
    script.cue("triple-blink", BLINK_CUE_TIME, 4);
    script.instruct("Close your left eye while each ring fills");
    script.cue("wink-left", WINK_TIME, 8);
    script.instruct("Close your right eye while each ring fills");
    script.cue("wink-right", WINK_TIME, 8);
    script.instruct("Look at each dot, wink with the eye you prefer while the ring fills");
    script.cueAt("wink-aim", WINK_TIME, aimed);
    script.instruct("Close both eyes for about 1 second at each ring");
    script.cue("both-closed", WINK_TIME, 4);
    script.instruct("Look at each button while it fills");
    script.show("hold", HOLD_TIME, Display::Button, buttons);
    script.instruct("Read the menu as if you were choosing");
    script.show("menu", MENU_TIME, Display::Menu, center);
    script.instruct("Read the text aloud, no sound is recorded");
    script.show("speech", SPEECH_TIME, Display::Speech, center);
    script.instruct("Smile while the ring fills");
    script.show("smile", SMILE_TIME, Display::Ring, center);
    return std::move(script).steps();
}

auto targetAt(
    const Step& step, double elapsed
) -> cv::Point2d
{
    if (step.phase != PHASE_PURSUIT)
    {
        return step.target;
    }
    double const angle = 2.0 * std::numbers::pi * elapsed / PURSUIT_TIME;
    return {0.5 + (0.4 * std::sin(2.0 * angle)), 0.5 + (0.4 * std::sin(3.0 * angle))};
}
