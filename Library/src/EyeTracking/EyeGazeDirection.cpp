#include "EyeTracking/EyeGazeDirection.hpp"

#include "opencv2/core/types.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <vector>

namespace
{

constexpr std::size_t GAZE_X = 0;
constexpr std::size_t GAZE_Y = 1;
constexpr std::size_t HEAD_X = 2;
constexpr std::size_t HEAD_Y = 3;

[[nodiscard]] auto median(
    std::vector<double> values
) -> double
{
    auto const middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::ranges::nth_element(values, middle);
    return *middle;
}

[[nodiscard]] auto nextDirection(
    int current, double value
) -> int
{
    if (current != 0 && value * current > EyeGazeDirection::DIRECTION_EXIT)
    {
        return current;
    }
    if (value > EyeGazeDirection::DIRECTION_ENTER)
    {
        return 1;
    }
    if (value < -EyeGazeDirection::DIRECTION_ENTER)
    {
        return -1;
    }
    return 0;
}

} // namespace

auto EyeGazeDirection::update(
    const EyeGazeSample& sample, Clock::time_point now
) -> EyeGazeDirectionOutput
{
    std::array<double, CHANNEL_COUNT> const values{
        sample.gazeX, sample.gazeY, sample.headX, sample.headY};
    auto const gazeOffset = [this, &sample]() -> cv::Point2d {
        return {
            (sample.gazeX - neutral(GAZE_X)) / GAZE_RANGE_X,
            (sample.gazeY - neutral(GAZE_Y)) / GAZE_RANGE_Y};
    };
    bool const learning = neutralHistory_.at(GAZE_X).size() < NEUTRAL_LEARNING_SAMPLES;
    auto const offset = learning ? cv::Point2d{} : gazeOffset();
    bool const lookingAway = std::max(std::abs(offset.x), std::abs(offset.y)) > DIRECTION_ENTER;
    if (!lookingAway || ++lookingAwaySamples_ % LOOKING_AWAY_INTERVAL == 0)
    {
        addNeutralSample(values);
    }

    auto const gaze = gazeOffset();
    double const rawX = gaze.x + (headWeight_ * (sample.headX - neutral(HEAD_X)) / HEAD_RANGE_X);
    double const rawY = gaze.y + (headWeight_ * (sample.headY - neutral(HEAD_Y)) / HEAD_RANGE_Y);

    auto const smoothed =
        filter_.update({static_cast<float>(rawX), static_cast<float>(rawY)}, 1.0, now);
    return directionTo(smoothed.x, smoothed.y);
}

auto EyeGazeDirection::updateFromScreen(
    cv::Point2f position
) -> EyeGazeDirectionOutput
{
    return directionTo((2.0 * position.x) - 1.0, (2.0 * position.y) - 1.0);
}

auto EyeGazeDirection::directionTo(
    double x, double y
) -> EyeGazeDirectionOutput
{
    horizontal_ = nextDirection(horizontal_, x);
    vertical_ = nextDirection(vertical_, y);
    return {
        .x = static_cast<float>(std::clamp(x, -1.0, 1.0)),
        .y = static_cast<float>(std::clamp(y, -1.0, 1.0)),
        .horizontal = horizontal_,
        .vertical = vertical_,
    };
}

void EyeGazeDirection::resetMotion()
{
    filter_.reset();
    horizontal_ = 0;
    vertical_ = 0;
}

void EyeGazeDirection::resetNeutral()
{
    for (auto& history : neutralHistory_)
    {
        history.clear();
    }
    lookingAwaySamples_ = 0;
}

void EyeGazeDirection::setHeadWeight(
    double weight
)
{
    headWeight_ = std::clamp(weight, 0.0, 1.0);
}

auto EyeGazeDirection::headWeight() const -> double
{
    return headWeight_;
}

void EyeGazeDirection::addNeutralSample(
    const std::array<double, CHANNEL_COUNT>& values
)
{
    for (std::size_t channel = 0; channel < CHANNEL_COUNT; ++channel)
    {
        auto& history = neutralHistory_.at(channel);
        history.push_back(values.at(channel));
        if (history.size() > NEUTRAL_WINDOW)
        {
            history.pop_front();
        }
    }
}

auto EyeGazeDirection::neutral(
    std::size_t channel
) const -> double
{
    auto const& history = neutralHistory_.at(channel);
    return history.empty() ? 0.0 : median({history.begin(), history.end()});
}
