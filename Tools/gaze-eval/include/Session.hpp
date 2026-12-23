#ifndef SESSION_HPP
#define SESSION_HPP

#include "opencv2/core/types.hpp"

#include <cstdint>
#include <string>
#include <vector>

enum class Display : std::uint8_t
{
    Dot,
    Instruction,
    Rest,
    Ring,
    Button,
    Menu,
    Speech,
};

struct Step
{
    std::string phase;
    cv::Point2d target;
    double duration = 0.0;
    std::string prompt;
    Display display = Display::Dot;
};

[[nodiscard]] auto gazeSession() -> std::vector<Step>;
[[nodiscard]] auto gestureSession() -> std::vector<Step>;
[[nodiscard]] auto targetAt(const Step& step, double elapsed) -> cv::Point2d;

#endif // SESSION_HPP
