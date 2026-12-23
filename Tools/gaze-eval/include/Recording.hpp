#ifndef RECORDING_HPP
#define RECORDING_HPP

#include "opencv2/core/types.hpp"

#include <filesystem>
#include <string>
#include <vector>

struct RecordedFrame
{
    double time = 0.0;
    std::string phase;
    cv::Point2d target;
};

struct RecordedScreen
{
    double width = 0.0;
    double height = 0.0;
    double distance = 0.0;
};

struct Recording
{
    RecordedScreen screen;
    std::vector<RecordedFrame> frames;
};

inline constexpr auto PHASE_PAUSE = "pause";
inline constexpr auto PHASE_CALIBRATE = "calibrate";
inline constexpr auto PHASE_SWEEP = "sweep";
inline constexpr auto PHASE_PURSUIT = "pursuit";

[[nodiscard]] auto videoPath(const std::filesystem::path& folder) -> std::filesystem::path;
[[nodiscard]] auto readRecording(const std::filesystem::path& folder) -> Recording;
void writeRecording(const std::filesystem::path& folder, const Recording& recording);

#endif // RECORDING_HPP
