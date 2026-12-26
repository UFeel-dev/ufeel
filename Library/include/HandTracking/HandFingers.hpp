#ifndef HANDTRACKING_HANDFINGERS_HPP
#define HANDTRACKING_HANDFINGERS_HPP

#include "HandTracking/HandTrackingResult.hpp"
#include "opencv2/core/types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace ufeel::internal
{

namespace landmark
{

constexpr std::size_t WRIST = 0;
constexpr std::size_t THUMB_BASE = 1;
constexpr std::size_t THUMB_TIP = 4;
constexpr std::size_t INDEX_BASE = 5;
constexpr std::size_t INDEX_TIP = 8;
constexpr std::size_t MIDDLE_BASE = 9;
constexpr std::size_t RING_BASE = 13;
constexpr std::size_t PINKY_BASE = 17;

} // namespace landmark

using HandPoints = std::array<cv::Point3f, HAND_LANDMARK_COUNT>;

struct HandFingerState
{
    std::array<float, HAND_FINGER_COUNT> curl{};
    std::uint32_t extended = 0;
};

[[nodiscard]] auto fingerState(const HandPoints& world) -> HandFingerState;

[[nodiscard]] auto palmLength(const HandPoints& points) -> float;

[[nodiscard]] auto handScale(const HandPoints& image) -> float;
[[nodiscard]] auto pinchDistance(const HandPoints& image) -> float;

[[nodiscard]] auto palmCenter(const HandPoints& points) -> cv::Point2f;

} // namespace ufeel::internal

#endif // HANDTRACKING_HANDFINGERS_HPP
