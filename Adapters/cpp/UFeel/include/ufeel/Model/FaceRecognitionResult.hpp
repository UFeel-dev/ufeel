#ifndef UFEEL_MODEL_FACERECOGNITIONRESULT_HPP
#define UFEEL_MODEL_FACERECOGNITIONRESULT_HPP

#include "ufeel.h"
#include "ufeel/Model/EmotionResult.hpp"

#include <cstdint>

namespace ufeel
{

enum class FaceRecognitionStatus : std::uint8_t
{
    InternalError = UFEEL_FACE_RECOGNITION_STATUS_INTERNAL_ERROR,
    InvalidProcessor = UFEEL_FACE_RECOGNITION_STATUS_INVALID_PROCESSOR,
    UnsupportedFeature = UFEEL_FACE_RECOGNITION_STATUS_UNSUPPORTED_FEATURE,
    FrameUnavailable = UFEEL_FACE_RECOGNITION_STATUS_FRAME_UNAVAILABLE,
    FaceUnavailable = UFEEL_FACE_RECOGNITION_STATUS_FACE_UNAVAILABLE,
    Remembering = UFEEL_FACE_RECOGNITION_STATUS_REMEMBERING,
    /** A remembered person is recognized. */
    Valid = UFEEL_FACE_RECOGNITION_STATUS_VALID,
    /** The face belongs to nobody remembered. */
    Unknown = UFEEL_FACE_RECOGNITION_STATUS_UNKNOWN,
    /** It is too early to tell who this is. */
    Checking = UFEEL_FACE_RECOGNITION_STATUS_CHECKING,
};

/** See UFeelFaceRecognitionResult in ufeel.h. */
struct FaceRecognitionResult
{
    FaceRecognitionStatus status = FaceRecognitionStatus::FrameUnavailable;
    std::uint32_t personId = 0;
    float similarity = 0.0F;
    float rememberProgress = 0.0F;
    FaceBox face;

    [[nodiscard]] auto isValid() const -> bool
    {
        return status == FaceRecognitionStatus::Valid;
    }
};

} // namespace ufeel

#endif // UFEEL_MODEL_FACERECOGNITIONRESULT_HPP
