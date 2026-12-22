#ifndef FACERECOGNITION_FACERECOGNITIONRESULT_HPP
#define FACERECOGNITION_FACERECOGNITIONRESULT_HPP

#include <cstdint>

enum class FaceRecognitionStatus : std::uint8_t
{
    FaceUnavailable,
    Checking,
    Unknown,
    Remembering,
    Valid,
    FrameUnavailable,
};

struct FaceRecognitionBox
{
    float x = 0.0F;
    float y = 0.0F;
    float width = 0.0F;
    float height = 0.0F;
};

struct FaceRecognitionResult
{
    FaceRecognitionStatus status = FaceRecognitionStatus::FaceUnavailable;
    /** 0 unless the status is Valid. */
    std::uint32_t personId = 0;
    float similarity = 0.0F;
    float rememberProgress = 0.0F;
    FaceRecognitionBox face;
};

#endif // FACERECOGNITION_FACERECOGNITIONRESULT_HPP
