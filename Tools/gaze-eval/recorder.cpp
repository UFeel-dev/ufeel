#include "Recording.hpp"
#include "Session.hpp"
#include "Utils/CameraList.hpp"
#include "Utils/CameraReader.hpp"
#include "opencv2/core.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgproc.hpp"
#include "opencv2/videoio.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <optional>
#include <raylib.h>
#include <span>
#include <sstream>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace
{

using Clock = std::chrono::steady_clock;

constexpr std::string_view USAGE =
    "Usage: ufeel_gaze_recorder --output FOLDER [--session gaze|gestures] [--camera INDEX]\n"
    "                           [--size 1280x720] [--screen-mm WIDTHxHEIGHT] [--distance-mm 600]\n";
constexpr double FRAME_RATE = 30.0;
constexpr double JPEG_QUALITY = 90.0;
constexpr Color BACKGROUND{.r = 24, .g = 26, .b = 28, .a = 255};
constexpr Color FOREGROUND{.r = 236, .g = 238, .b = 240, .a = 255};
constexpr Color OUTLINE{.r = 72, .g = 78, .b = 84, .a = 255};
constexpr Color SECONDARY{.r = 150, .g = 156, .b = 162, .a = 255};

enum class StepEnd : std::uint8_t
{
    Done,
    Skip,
    Quit,
};

struct Options
{
    std::filesystem::path output;
    int camera = 0;
    cv::Size size{1280, 720};
    cv::Size screen;
    double distance = 600.0;
    bool gestures = false;
};

[[nodiscard]] auto parseSize(
    const std::string& text
) -> cv::Size
{
    cv::Size size;
    char separator = 0;
    std::istringstream input(text);
    if (!(input >> size.width >> separator >> size.height) || separator != 'x' || !input.eof() ||
        size.empty())
    {
        throw std::invalid_argument("Expected WIDTHxHEIGHT, got " + text);
    }
    return size;
}

[[nodiscard]] auto parseOptions(
    const std::vector<std::string>& arguments
) -> Options
{
    Options options;
    for (std::size_t index = 0; index < arguments.size(); index += 2)
    {
        auto const& name = arguments.at(index);
        if (index + 1 >= arguments.size())
        {
            throw std::invalid_argument("Missing value for " + name);
        }
        auto const& value = arguments.at(index + 1);
        if (name == "--output")
        {
            options.output = value;
        }
        else if (name == "--session")
        {
            if (value != "gaze" && value != "gestures")
            {
                throw std::invalid_argument("Unknown session " + value);
            }
            options.gestures = value == "gestures";
        }
        else if (name == "--camera")
        {
            options.camera = std::stoi(value);
        }
        else if (name == "--size")
        {
            options.size = parseSize(value);
        }
        else if (name == "--screen-mm")
        {
            options.screen = parseSize(value);
        }
        else if (name == "--distance-mm")
        {
            options.distance = std::stod(value);
        }
        else
        {
            throw std::invalid_argument("Unknown option " + name);
        }
    }
    if (options.output.empty() || !(options.distance > 0.0))
    {
        throw std::invalid_argument("--output and a positive distance are required");
    }
    if (std::filesystem::exists(options.output))
    {
        throw std::invalid_argument(options.output.string() + " already exists");
    }
    return options;
}

class CameraRecorder
{
public:

    CameraRecorder(
        const Options& options
    )
        : folder_(options.output)
        , camera_(
              CameraSettings{
                  .index = options.camera,
                  .path = {},
                  .width = options.size.width,
                  .height = options.size.height,
                  .format = CameraFormat::Mjpg,
              }
          )
        , thread_([this](const std::stop_token& stop) -> void { run(stop); })
    {
    }

    void start()
    {
        std::filesystem::create_directories(folder_);
        std::scoped_lock const lock(mutex_);
        start_ = Clock::now();
    }

    void show(
        std::string phase, cv::Point2d target
    )
    {
        std::scoped_lock const lock(mutex_);
        phase_ = std::move(phase);
        target_ = target;
    }

    [[nodiscard]] auto stop() -> std::vector<RecordedFrame>
    {
        thread_.request_stop();
        thread_.join();
        writer_.release();
        if (failure_)
        {
            std::rethrow_exception(failure_);
        }
        return std::move(frames_);
    }

    [[nodiscard]] auto failed() const -> bool
    {
        return failed_;
    }

    [[nodiscard]] auto preview() -> cv::Mat
    {
        std::scoped_lock const lock(mutex_);
        return std::exchange(preview_, {});
    }

private:

    void run(
        const std::stop_token& stop
    )
    {
        try
        {
            while (!stop.stop_requested())
            {
                if (camera_.grab() != FrameRead::Frame)
                {
                    std::this_thread::sleep_for(std::chrono::milliseconds(5));
                    continue;
                }
                auto const now = Clock::now();
                std::optional<RecordedFrame> recorded;
                {
                    std::scoped_lock const lock(mutex_);
                    if (start_)
                    {
                        recorded = RecordedFrame{
                            .time = std::chrono::duration<double>(now - *start_).count(),
                            .phase = phase_,
                            .target = target_,
                        };
                    }
                }
                cv::Mat image;
                if (!camera_.retrieve(image))
                {
                    continue;
                }
                if (recorded)
                {
                    write(image, *recorded);
                    continue;
                }
                std::scoped_lock const lock(mutex_);
                preview_ = image.clone();
            }
        }
        catch (...)
        {
            failure_ = std::current_exception();
            failed_ = true;
        }
    }

    void write(
        const cv::Mat& image, const RecordedFrame& frame
    )
    {
        if (!writer_.isOpened())
        {
            auto const path = videoPath(folder_).string();
            if (!writer_.open(
                    path,
                    cv::CAP_OPENCV_MJPEG,
                    cv::VideoWriter::fourcc('M', 'J', 'P', 'G'),
                    FRAME_RATE,
                    image.size()
                ))
            {
                throw std::runtime_error("Cannot write " + path);
            }
            writer_.set(cv::VIDEOWRITER_PROP_QUALITY, JPEG_QUALITY);
        }
        writer_.write(image);
        frames_.push_back(frame);
    }

    std::filesystem::path folder_;
    CameraReader camera_;
    cv::VideoWriter writer_;
    std::vector<RecordedFrame> frames_;
    std::exception_ptr failure_;
    std::atomic<bool> failed_ = false;
    std::mutex mutex_;
    std::optional<Clock::time_point> start_;
    std::string phase_ = PHASE_PAUSE;
    cv::Point2d target_{0.5, 0.5};
    cv::Mat preview_;
    std::jthread thread_;
};

class Window
{
public:

    Window()
    {
        SetTraceLogLevel(LOG_WARNING);
        SetConfigFlags(
            static_cast<unsigned>(FLAG_VSYNC_HINT) | static_cast<unsigned>(FLAG_FULLSCREEN_MODE) |
            static_cast<unsigned>(FLAG_MSAA_4X_HINT)
        );
        InitWindow(0, 0, "UFeel gaze recorder");
        if (!IsWindowReady())
        {
            throw std::runtime_error("Cannot open a window");
        }
        HideCursor();
    }

    ~Window()
    {
        if (preview_)
        {
            UnloadTexture(*preview_);
        }
        CloseWindow();
    }

    Window(const Window&) = delete;
    auto operator=(const Window&) -> Window& = delete;
    Window(Window&&) = delete;
    auto operator=(Window&&) -> Window& = delete;

    void drawStart(
        const cv::Mat& image, const std::string& folder
    )
    {
        if (!image.empty())
        {
            cv::Mat pixels;
            cv::cvtColor(image, pixels, cv::COLOR_BGR2RGBA);
            cv::flip(pixels, pixels, 1);
            if (!preview_)
            {
                preview_ = LoadTextureFromImage(
                    {.data = pixels.data,
                     .width = pixels.cols,
                     .height = pixels.rows,
                     .mipmaps = 1,
                     .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8}
                );
            }
            else
            {
                UpdateTexture(*preview_, pixels.data);
            }
        }
        BeginDrawing();
        ClearBackground(BACKGROUND);
        auto const height = static_cast<float>(GetScreenHeight());
        if (preview_)
        {
            float const scale = 0.55F * height / static_cast<float>(preview_->height);
            DrawTextureEx(
                *preview_,
                {.x = (static_cast<float>(GetScreenWidth()) -
                       (static_cast<float>(preview_->width) * scale)) *
                      0.5F,
                 .y = height * 0.1F},
                0.0F,
                scale,
                WHITE
            );
        }
        text(
            preview_ ? "Space to start, Esc to quit" : "Waiting for the camera",
            0.72,
            0.035,
            FOREGROUND
        );
        text("Records your video to " + folder, 0.79, 0.022, SECONDARY);
        EndDrawing();
    }

    static void drawStep(
        const Step& step, cv::Point2d target, double elapsed
    )
    {
        BeginDrawing();
        ClearBackground(BACKGROUND);
        auto const progress = static_cast<float>(std::min(elapsed / step.duration, 1.0));
        switch (step.display)
        {
        case Display::Dot:
            if (!step.prompt.empty())
            {
                text(step.prompt, 0.36, 0.04, FOREGROUND);
            }
            dot(target, static_cast<float>(std::max(1.0 - elapsed, 0.0)));
            break;
        case Display::Instruction:
            text(step.prompt, 0.4, 0.04, FOREGROUND);
            text("Space to start, S to skip", 0.56, 0.025, SECONDARY);
            break;
        case Display::Rest:
            dot(target, 0.0F);
            break;
        case Display::Ring:
            dot(target, 0.0F);
            ring(target, progress);
            break;
        case Display::Button:
            button("Select", target, progress);
            break;
        case Display::Menu:
            drawMenu();
            break;
        case Display::Speech:
            text("The old lighthouse keeper counts every ship", 0.38, 0.035, FOREGROUND);
            text("that passes the rocks before the fog comes back,", 0.45, 0.035, FOREGROUND);
            text("then he writes the number in a small blue book.", 0.52, 0.035, FOREGROUND);
            break;
        }
        EndDrawing();
    }

private:

    [[nodiscard]] static auto onScreen(
        cv::Point2d point
    ) -> Vector2
    {
        return {
            .x = static_cast<float>(point.x * GetScreenWidth()),
            .y = static_cast<float>(point.y * GetScreenHeight())};
    }

    static void dot(
        cv::Point2d target, float growth
    )
    {
        auto const position = onScreen(target);
        auto const size = static_cast<float>(GetScreenHeight());
        DrawCircleV(position, size * (0.012F + (0.02F * growth)), FOREGROUND);
        DrawCircleV(position, size * 0.004F, BACKGROUND);
    }

    static void ring(
        cv::Point2d target, float progress
    )
    {
        auto const size = static_cast<float>(GetScreenHeight());
        auto const draw = [&](float share, Color color) -> void {
            DrawRing(
                onScreen(target),
                size * 0.04F,
                size * 0.05F,
                -90.0F,
                -90.0F + (360.0F * share),
                64,
                color
            );
        };
        draw(1.0F, OUTLINE);
        draw(progress, FOREGROUND);
    }

    static void button(
        const char* label, cv::Point2d target, float progress
    )
    {
        auto const center = onScreen(target);
        auto const width = 0.2F * static_cast<float>(GetScreenWidth());
        auto const height = 0.2F * static_cast<float>(GetScreenHeight());
        Rectangle const area{
            .x = center.x - (width * 0.5F),
            .y = center.y - (height * 0.5F),
            .width = width,
            .height = height};
        DrawRectangleRec(
            {.x = area.x, .y = area.y, .width = width * progress, .height = height}, OUTLINE
        );
        DrawRectangleLinesEx(area, 2.0F, SECONDARY);
        int const size = static_cast<int>(height * 0.2F);
        DrawText(
            label,
            static_cast<int>(center.x) - (MeasureText(label, size) / 2),
            static_cast<int>(center.y) - (size / 2),
            size,
            FOREGROUND
        );
    }

    static void drawMenu()
    {
        double y = 0.22;
        for (auto const* entry :
             {"Continue", "New game", "Levels", "Players", "Sound", "Calibration", "Credits"})
        {
            text(entry, y, 0.04, FOREGROUND);
            y += 0.075;
        }
        button("Select", {0.5, 0.87}, 0.0F);
        button("Back", {0.12, 0.12}, 0.0F);
    }

    static void text(
        const std::string& value, double y, double size, Color color
    )
    {
        int const height = static_cast<int>(size * GetScreenHeight());
        DrawText(
            value.c_str(),
            (GetScreenWidth() - MeasureText(value.c_str(), height)) / 2,
            static_cast<int>(y * GetScreenHeight()),
            height,
            color
        );
    }

    std::optional<Texture2D> preview_;
};

[[nodiscard]] auto waitForStart(
    Window& window, CameraRecorder& recorder, const std::string& folder
) -> bool
{
    bool ready = false;
    while (!WindowShouldClose() && !recorder.failed())
    {
        auto const image = recorder.preview();
        ready = ready || !image.empty();
        window.drawStart(image, folder);
        if (ready && IsKeyPressed(KEY_SPACE))
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] auto runStep(
    CameraRecorder& recorder, const Step& step
) -> StepEnd
{
    bool const waiting = step.display == Display::Instruction;
    auto const start = Clock::now();
    while (true)
    {
        double const elapsed = std::chrono::duration<double>(Clock::now() - start).count();
        if (!waiting && elapsed >= step.duration)
        {
            return StepEnd::Done;
        }
        auto const target = targetAt(step, elapsed);
        Window::drawStep(step, target, elapsed);
        recorder.show(step.phase, target);
        if (WindowShouldClose() || recorder.failed())
        {
            return StepEnd::Quit;
        }
        if (waiting && IsKeyPressed(KEY_SPACE))
        {
            return StepEnd::Done;
        }
        if (waiting && IsKeyPressed(KEY_S))
        {
            return StepEnd::Skip;
        }
    }
}

[[nodiscard]] auto runScript(
    CameraRecorder& recorder, const std::vector<Step>& steps
) -> bool
{
    bool skipping = false;
    for (auto const& step : steps)
    {
        if (skipping && step.display != Display::Instruction)
        {
            continue;
        }
        auto const end = runStep(recorder, step);
        if (end == StepEnd::Quit)
        {
            return false;
        }
        skipping = end == StepEnd::Skip;
    }
    return true;
}

[[nodiscard]] auto screenOf(
    const Options& options
) -> RecordedScreen
{
    int const monitor = GetCurrentMonitor();
    cv::Size const size =
        options.screen.empty()
            ? cv::Size(GetMonitorPhysicalWidth(monitor), GetMonitorPhysicalHeight(monitor))
            : options.screen;
    if (size.empty())
    {
        throw std::runtime_error("Unknown screen size, set it with --screen-mm");
    }
    return {
        .width = static_cast<double>(size.width),
        .height = static_cast<double>(size.height),
        .distance = options.distance,
    };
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
        Window window;
        Recording recording{.screen = screenOf(options), .frames = {}};
        CameraRecorder recorder(options);
        bool complete = false;
        if (waitForStart(window, recorder, options.output.string()))
        {
            recorder.start();
            complete = runScript(recorder, options.gestures ? gestureSession() : gazeSession());
        }
        recording.frames = recorder.stop();
        if (!complete || recording.frames.empty())
        {
            std::filesystem::remove(videoPath(options.output));
            std::filesystem::remove(options.output);
            std::cout << "Nothing saved\n";
            return 1;
        }
        writeRecording(options.output, recording);
        std::cout << options.output.string() << ": " << recording.frames.size() << " frames, "
                  << static_cast<double>(recording.frames.size()) / recording.frames.back().time
                  << " fps, screen " << recording.screen.width << 'x' << recording.screen.height
                  << " mm\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n' << USAGE;
        return 1;
    }
}
