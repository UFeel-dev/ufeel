#ifndef EYETRACKING_EYEGAZEDIRECTION_HPP
#define EYETRACKING_EYEGAZEDIRECTION_HPP

#include "EyeTracking/EyeTrackingFilter.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <deque>

struct EyeGazeSample
{
    double gazeX = 0.0;
    double gazeY = 0.0;
    double headX = 0.0;
    double headY = 0.0;
};

struct EyeGazeDirectionOutput
{
    float x = 0.0F;
    float y = 0.0F;
    int horizontal = 0;
    int vertical = 0;
};

class EyeGazeDirection
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr double GAZE_RANGE_X = 0.12;
    static constexpr double GAZE_RANGE_Y = 0.11;
    static constexpr double HEAD_RANGE_X = 0.26;
    static constexpr double HEAD_RANGE_Y = 0.18;
    static constexpr double DIRECTION_NOISE = 0.15;
    static constexpr double DIRECTION_ENTER = 0.6;
    static constexpr double DIRECTION_EXIT = 0.3;
    static constexpr std::size_t NEUTRAL_WINDOW = 600;
    static constexpr std::size_t NEUTRAL_LEARNING_SAMPLES = 60;
    static constexpr std::size_t LOOKING_AWAY_INTERVAL = 3;

    auto update(const EyeGazeSample& sample, Clock::time_point now) -> EyeGazeDirectionOutput;
    auto updateFromScreen(cv::Point2f position) -> EyeGazeDirectionOutput;

    void resetMotion();
    void resetNeutral();

    void setHeadWeight(double weight);
    [[nodiscard]] auto headWeight() const -> double;

private:

    static constexpr std::size_t CHANNEL_COUNT = 4;

    void addNeutralSample(const std::array<double, CHANNEL_COUNT>& values);
    [[nodiscard]] auto neutral(std::size_t channel) const -> double;
    auto directionTo(double x, double y) -> EyeGazeDirectionOutput;

    std::array<std::deque<double>, CHANNEL_COUNT> neutralHistory_;
    double headWeight_ = 0.0;
    std::size_t lookingAwaySamples_ = 0;
    EyeTrackingFilter filter_{DIRECTION_NOISE};
    int horizontal_ = 0;
    int vertical_ = 0;
};

#endif // EYETRACKING_EYEGAZEDIRECTION_HPP
