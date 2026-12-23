#include "Recording.hpp"

#include <filesystem>
#include <fstream>
#include <ios>
#include <sstream>
#include <stdexcept>
#include <string>

namespace
{

constexpr auto SCREEN_HEADER = "screen_width_mm,screen_height_mm,distance_mm";
constexpr auto FRAME_HEADER = "time_s,phase,target_x,target_y";

[[nodiscard]] auto framesPath(
    const std::filesystem::path& folder
) -> std::filesystem::path
{
    return folder / "frames.csv";
}

} // namespace

auto videoPath(
    const std::filesystem::path& folder
) -> std::filesystem::path
{
    return folder / "video.avi";
}

auto readRecording(
    const std::filesystem::path& folder
) -> Recording
{
    auto const path = framesPath(folder);
    std::ifstream file(path);
    auto const fail = [&path](const std::string& reason) -> std::runtime_error {
        return std::runtime_error(path.string() + ": " + reason);
    };
    if (!file)
    {
        throw fail("cannot be read");
    }

    Recording recording;
    std::string line;
    char comma = 0;
    std::getline(file, line);
    if (line != SCREEN_HEADER || !std::getline(file, line) ||
        !(std::istringstream(line) >> recording.screen.width >> comma >> recording.screen.height >>
          comma >> recording.screen.distance) ||
        !(recording.screen.width > 0.0) || !(recording.screen.height > 0.0) ||
        !(recording.screen.distance > 0.0) || !std::getline(file, line) || line != FRAME_HEADER)
    {
        throw fail("is not a gaze recording");
    }
    while (std::getline(file, line))
    {
        RecordedFrame frame;
        std::istringstream row(line);
        if (!(row >> frame.time >> comma) || !std::getline(row, frame.phase, ',') ||
            !(row >> frame.target.x >> comma >> frame.target.y))
        {
            throw fail("has an invalid line: " + line);
        }
        recording.frames.push_back(frame);
    }
    return recording;
}

void writeRecording(
    const std::filesystem::path& folder, const Recording& recording
)
{
    std::ofstream file(framesPath(folder));
    file.precision(10);
    file << SCREEN_HEADER << '\n'
         << recording.screen.width << ',' << recording.screen.height << ','
         << recording.screen.distance << '\n'
         << FRAME_HEADER << '\n';
    for (auto const& frame : recording.frames)
    {
        file << frame.time << ',' << frame.phase << ',' << frame.target.x << ',' << frame.target.y
             << '\n';
    }
    if (!file.flush())
    {
        throw std::runtime_error("Cannot write " + framesPath(folder).string());
    }
}
