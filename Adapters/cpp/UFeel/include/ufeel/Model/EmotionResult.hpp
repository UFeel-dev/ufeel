#ifndef UFEEL_MODEL_EMOTIONRESULT_HPP
#define UFEEL_MODEL_EMOTIONRESULT_HPP

#include "ufeel.h"

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace ufeel
{

enum class EmotionStatus : std::uint8_t
{
    InternalError = UFEEL_EMOTIONS_STATUS_INTERNAL_ERROR,
    InvalidProcessor = UFEEL_EMOTIONS_STATUS_INVALID_PROCESSOR,
    UnsupportedFeature = UFEEL_EMOTIONS_STATUS_UNSUPPORTED_FEATURE,
    FrameUnavailable = UFEEL_EMOTIONS_STATUS_FRAME_UNAVAILABLE,
    FaceUnavailable = UFEEL_EMOTIONS_STATUS_FACE_UNAVAILABLE,
    Calibrating = UFEEL_EMOTIONS_STATUS_CALIBRATING,
    Valid = UFEEL_EMOTIONS_STATUS_VALID,
    NoEmotion = UFEEL_EMOTIONS_STATUS_NO_EMOTION,
};

enum class Emotion : std::uint8_t
{
    Angry,
    Disgusted,
    Fearful,
    Happy,
    Neutral,
    Sad,
    Surprised,
};

/** Normalized to the frame (0..1, origin top-left). */
struct FaceBox
{
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;

    auto operator==(const FaceBox&) const -> bool = default;
};

enum class AffectSource : std::uint8_t
{
    None = UFEEL_AFFECT_SOURCE_NONE,
    /** Derived from the emotion probabilities. */
    Emotions = UFEEL_AFFECT_SOURCE_EMOTIONS,
    /** Read from the face by the model. */
    Model = UFEEL_AFFECT_SOURCE_MODEL,
};

/** Smoothed, -1..1, 0 is the neutral midpoint. */
struct Affect
{
    float valence = 0.0F;
    float arousal = 0.0F;
    AffectSource source = AffectSource::None;

    auto operator==(const Affect&) const -> bool = default;
};

struct EmotionResult
{
    EmotionStatus status = EmotionStatus::FrameUnavailable;
    /** Smoothed emotions that passed their threshold. */
    std::map<std::string, float, std::less<>> scores;
    /** Every class's probability for the processed frame. */
    std::map<std::string, float, std::less<>> probabilities;
    std::optional<FaceBox> face;
    std::optional<Affect> affect;

    [[nodiscard]] auto isValid() const -> bool
    {
        return status == EmotionStatus::Valid;
    }

    [[nodiscard]] auto facePresent() const -> bool
    {
        return status == EmotionStatus::Valid || status == EmotionStatus::NoEmotion ||
               status == EmotionStatus::Calibrating;
    }

    [[nodiscard]] auto dominant() const -> std::optional<Emotion>;
};

[[nodiscard]] auto parseEmotion(std::string_view label) -> std::optional<Emotion>;

[[nodiscard]] auto toString(Emotion emotion) -> std::string_view;

} // namespace ufeel

#endif // UFEEL_MODEL_EMOTIONRESULT_HPP
