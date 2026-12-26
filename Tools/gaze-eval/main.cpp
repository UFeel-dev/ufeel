#include "Evaluation.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "Recording.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/imgproc.hpp"
#include "opencv2/videoio.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <future>
#include <iomanip>
#include <iostream>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace
{

constexpr std::string_view USAGE =
    "Usage: ufeel_gaze_eval --models FOLDER [--scale 0.5] RECORDING...\n";

struct Options
{
    std::string models;
    double scale = 1.0;
    std::vector<std::filesystem::path> recordings;
};

auto parseOptions(
    const std::vector<std::string>& arguments
) -> Options
{
    Options options;
    for (std::size_t index = 0; index < arguments.size(); ++index)
    {
        auto const& argument = arguments.at(index);
        if (argument == "--models" && index + 1 < arguments.size())
        {
            options.models = arguments.at(++index);
        }
        else if (argument == "--scale" && index + 1 < arguments.size())
        {
            options.scale = std::stod(arguments.at(++index));
        }
        else if (argument.starts_with("--"))
        {
            throw std::invalid_argument("Unknown option " + argument);
        }
        else
        {
            options.recordings.emplace_back(argument);
        }
    }
    if (options.models.empty() || options.recordings.empty() || !(options.scale > 0.0))
    {
        throw std::invalid_argument("--models, a recording and a positive scale are required");
    }
    return options;
}

auto replay(
    const Options& options,
    const std::filesystem::path& folder,
    const Recording& recording,
    CalibrationPhases calibration
) -> EvaluationReport
{
    cv::VideoCapture video(videoPath(folder).string(), cv::CAP_OPENCV_MJPEG);
    if (!video.isOpened())
    {
        throw std::runtime_error("Cannot open " + videoPath(folder).string());
    }
    EyeTrackingDetector detector(options.models);
    return evaluate(detector, recording, calibration, [&](std::size_t index) -> cv::Mat {
        cv::Mat image;
        if (!video.read(image))
        {
            throw std::runtime_error(
                videoPath(folder).string() + " ends before frame " + std::to_string(index)
            );
        }
        if (options.scale != 1.0)
        {
            cv::resize(image, image, {}, options.scale, options.scale, cv::INTER_AREA);
        }
        return image;
    });
}

class Row
{
public:

    explicit Row(
        std::string_view name
    )
    {
        line_ << "  " << std::left << std::setw(12) << name << std::right << std::fixed;
    }

    ~Row()
    {
        std::cout << line_.str() << '\n';
    }

    Row(const Row&) = delete;
    auto operator=(const Row&) -> Row& = delete;
    Row(Row&&) = delete;
    auto operator=(Row&&) -> Row& = delete;

    void title(
        std::string_view text
    )
    {
        line_ << std::setw(COLUMN_WIDTH) << text;
    }

    void value(
        double number, int decimals, std::string_view unit
    )
    {
        std::ostringstream cell;
        if (std::isfinite(number))
        {
            cell << std::fixed << std::setprecision(decimals) << number << unit;
        }
        else
        {
            cell << '-';
        }
        title(cell.str());
    }

private:

    static constexpr int COLUMN_WIDTH = 12;

    std::ostringstream line_;
};

void printUncalibrated(
    const EvaluationReport& report
)
{
    std::cout << "\nNo calibration\n";
    Row("phase").title("directions");
    for (auto const& phase : report.phases)
    {
        Row(phase.phase).value(phase.directionAccuracy * 100.0, 0, "%");
    }
}

void printCalibrated(
    std::string_view name, const EvaluationReport& report
)
{
    std::cout << '\n' << name;
    if (!report.calibrated)
    {
        std::cout << " failed: " << report.calibrationFailure << '\n';
        return;
    }
    std::cout << " (validation error " << report.calibrationError << ")\n";
    {
        Row header("phase");
        for (auto const* title :
             {"mean", "median", "jitter", "zone", "directions", "lost", "response"})
        {
            header.title(title);
        }
    }
    for (auto const& phase : report.phases)
    {
        Row row(phase.phase);
        row.value(phase.meanError, 2, " deg");
        row.value(phase.medianError, 2, " deg");
        row.value(phase.jitter, 2, " deg");
        row.value(phase.zoneAccuracy * 100.0, 0, "%");
        row.value(phase.directionAccuracy * 100.0, 0, "%");
        row.value(phase.lost * 100.0, 0, "%");
        row.value(phase.responseTime * 1000.0, 0, " ms");
    }
}

} // namespace

auto main(
    int argc, char** argv
) -> int
{
    try
    {
        auto const values = std::span(argv, static_cast<std::size_t>(argc)).subspan(1);
        std::vector<std::string> const arguments(values.begin(), values.end());
        if (!arguments.empty() && arguments.front() == "--help")
        {
            std::cout << USAGE;
            return 0;
        }
        auto const options = parseOptions(arguments);
        for (auto const& folder : options.recordings)
        {
            auto const recording = readRecording(folder);
            std::array<std::future<EvaluationReport>, 3> reports;
            for (std::size_t run = 0; run < reports.size(); ++run)
            {
                reports.at(run) = std::async(std::launch::async, [&, run]() -> EvaluationReport {
                    return replay(options, folder, recording, static_cast<CalibrationPhases>(run));
                });
            }
            std::cout << folder.string() << ": " << recording.frames.size() << " frames\n";
            printUncalibrated(reports.at(0).get());
            printCalibrated("Calibration", reports.at(1).get());
            printCalibrated("Calibration with head movement", reports.at(2).get());
        }
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n' << USAGE;
        return 1;
    }
}
