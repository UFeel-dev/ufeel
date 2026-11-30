#ifndef EMOTIONS_EMOTIONRESULT_HPP
#define EMOTIONS_EMOTIONRESULT_HPP

#include <cstdint>
#include <map>
#include <string>

enum class EmotionStatus : std::uint8_t
{
    FaceUnavailable,
    Valid,
    FrameUnavailable,
    NoEmotion,
    Calibrating,
};

struct EmotionResult
{
    EmotionStatus status = EmotionStatus::FrameUnavailable;
    std::map<std::string, float> emotions;

    [[nodiscard]] auto facePresent() const -> bool
    {
        return status == EmotionStatus::Valid || status == EmotionStatus::NoEmotion ||
               status == EmotionStatus::Calibrating;
    }

    auto operator==(const EmotionResult& other) const -> bool = default;
};

#endif // EMOTIONS_EMOTIONRESULT_HPP
