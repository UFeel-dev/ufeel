#ifndef UFEEL_MODEL_DETECTION_HPP
#define UFEEL_MODEL_DETECTION_HPP

#include "ufeel/Model/Flags.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ufeel
{

enum class DetectionType : std::uint8_t
{
    None = 0U,
    Emotions = 1U << 0U,
    EyeTracking = 1U << 1U,
    SpeechToText = 1U << 2U,
    HeartRate = 1U << 3U,
    HandTracking = 1U << 4U,
    BodyTracking = 1U << 5U,
    FaceRecognition = 1U << 6U,
};

template <> struct EnableFlags<DetectionType> : std::true_type
{
};

inline constexpr std::array<DetectionType, 7> singleDetectionTypes{
    DetectionType::Emotions,
    DetectionType::EyeTracking,
    DetectionType::SpeechToText,
    DetectionType::HeartRate,
    DetectionType::HandTracking,
    DetectionType::BodyTracking,
    DetectionType::FaceRecognition,
};

inline constexpr DetectionType allDetectionTypes =
    DetectionType::Emotions | DetectionType::EyeTracking | DetectionType::SpeechToText |
    DetectionType::HeartRate | DetectionType::HandTracking | DetectionType::BodyTracking |
    DetectionType::FaceRecognition;

/** They follow a movement, so they need every camera frame. */
inline constexpr DetectionType motionDetectionTypes =
    DetectionType::HandTracking | DetectionType::BodyTracking;

inline constexpr DetectionType imageDetectionTypes =
    DetectionType::Emotions | DetectionType::EyeTracking | DetectionType::FaceRecognition |
    motionDetectionTypes;

[[nodiscard]] auto detectionIndex(DetectionType feature) -> std::size_t;

} // namespace ufeel

#endif // UFEEL_MODEL_DETECTION_HPP
