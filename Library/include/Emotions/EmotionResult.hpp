#ifndef EMOTIONS_EMOTIONRESULT_HPP
#define EMOTIONS_EMOTIONRESULT_HPP

#include <cstdint>
#include <map>
#include <optional>
#include <string>

enum class EmotionStatus : std::uint8_t
{
    FaceUnavailable,
    Valid,
    FrameUnavailable,
    NoEmotion,
    Calibrating,
};

/** Normalized to the frame (0..1, origin top-left). */
struct EmotionFaceBox
{
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;

    auto operator==(const EmotionFaceBox& other) const -> bool = default;
};

enum class AffectSource : std::uint8_t
{
    Emotions,
    Model,
};

struct Affect
{
    float valence = 0.0F;
    float arousal = 0.0F;
    AffectSource source = AffectSource::Emotions;

    auto operator==(const Affect& other) const -> bool = default;
};

struct EmotionResult
{
    EmotionStatus status = EmotionStatus::FrameUnavailable;
    std::map<std::string, float> emotions;
    std::map<std::string, float> scores;
    std::optional<EmotionFaceBox> face;
    std::optional<Affect> affect;

    [[nodiscard]] auto facePresent() const -> bool
    {
        return status == EmotionStatus::Valid || status == EmotionStatus::NoEmotion ||
               status == EmotionStatus::Calibrating;
    }

    auto operator==(const EmotionResult& other) const -> bool = default;
};

#endif // EMOTIONS_EMOTIONRESULT_HPP
