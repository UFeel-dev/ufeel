#include "DataProcessor.hpp"
#include "FaceRecognition/FaceRecognitionResult.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/FrameConversion.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "opencv2/core/mat.hpp"
#include "ufeel.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <new>

using ufeel::internal::convertFrame;
using ufeel::internal::FrameCopyPolicy;
using ufeel::internal::guarded;
using ufeel::internal::guardedFeature;
using ufeel::internal::guardedVoid;
using ufeel::internal::isNonEmpty;
using ufeel::internal::ProcessorBackend;
using ufeel::internal::toUFeelStatus;

namespace
{

auto toUFeelFaceRecognitionStatus(
    FaceRecognitionStatus status
) -> int32_t
{
    switch (status)
    {
    case FaceRecognitionStatus::FaceUnavailable:
        return UFEEL_FACE_RECOGNITION_STATUS_FACE_UNAVAILABLE;
    case FaceRecognitionStatus::Checking:
        return UFEEL_FACE_RECOGNITION_STATUS_CHECKING;
    case FaceRecognitionStatus::Unknown:
        return UFEEL_FACE_RECOGNITION_STATUS_UNKNOWN;
    case FaceRecognitionStatus::Remembering:
        return UFEEL_FACE_RECOGNITION_STATUS_REMEMBERING;
    case FaceRecognitionStatus::Valid:
        return UFEEL_FACE_RECOGNITION_STATUS_VALID;
    case FaceRecognitionStatus::FrameUnavailable:
        return UFEEL_FACE_RECOGNITION_STATUS_FRAME_UNAVAILABLE;
    }
    return UFEEL_FACE_RECOGNITION_STATUS_INTERNAL_ERROR;
}

auto recognitionStatus(
    ProcessorBackend& backend
) -> int32_t
{
    return backend.getFaceRecognition().status == FaceRecognitionStatus::Valid
               ? UFEEL_STATUS_OK
               : UFEEL_STATUS_NO_FACE_RECOGNITION;
}

auto recognitionOutcome(
    ProcessorBackend& backend, DataProcessorStatus updateStatus
) -> int32_t
{
    return updateStatus == DataProcessorStatus::Ok ? recognitionStatus(backend)
                                                   : int32_t{toUFeelStatus(updateStatus)};
}

} // namespace

extern "C" {

auto ufeel_update_face_recognition(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_update_face_recognition", processor, [](ProcessorBackend& backend) -> int32_t {
            return recognitionOutcome(backend, backend.updateFaceRecognition());
        }
    );
}

auto ufeel_update_face_recognition_from_frame(
    UFeelProcessor* processor, const UFeelFrame* frame
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_update_face_recognition_from_frame",
        processor,
        [frame](ProcessorBackend& backend) -> int32_t {
            const cv::Mat converted = convertFrame(frame, FrameCopyPolicy::Borrow);
            if (converted.empty())
            {
                return UFEEL_STATUS_INVALID_FRAME;
            }
            return recognitionOutcome(backend, backend.updateFaceRecognitionFromFrame(converted));
        }
    );
}

auto ufeel_get_face_recognition_result(
    UFeelProcessor* processor, UFeelFaceRecognitionResult* result
) -> int32_t
{
    if (result != nullptr)
    {
        *result = {};
        result->status = processor == nullptr ? UFEEL_FACE_RECOGNITION_STATUS_INVALID_PROCESSOR
                                              : UFEEL_FACE_RECOGNITION_STATUS_UNSUPPORTED_FEATURE;
    }
    return guardedFeature<FaceRecognition>(
        "ufeel_get_face_recognition_result",
        processor,
        result != nullptr,
        [result](ProcessorBackend& backend) -> int32_t {
            const auto recognition = backend.getFaceRecognition();
            result->status = toUFeelFaceRecognitionStatus(recognition.status);
            result->personId = recognition.personId;
            result->similarity = recognition.similarity;
            result->rememberProgress = recognition.rememberProgress;
            result->face = {
                .x = recognition.face.x,
                .y = recognition.face.y,
                .width = recognition.face.width,
                .height = recognition.face.height};
            return recognitionStatus(backend);
        }
    );
}

auto ufeel_create_face_recognition_result() -> UFeelFaceRecognitionResult*
{
    return guarded(
        "ufeel_create_face_recognition_result",
        static_cast<UFeelFaceRecognitionResult*>(nullptr),
        [] -> UFeelFaceRecognitionResult* { return new UFeelFaceRecognitionResult{}; }
    );
}

void ufeel_free_face_recognition_result(
    UFeelFaceRecognitionResult* result
)
{
    guardedVoid("ufeel_free_face_recognition_result", [result] -> void { delete result; });
}

auto ufeel_begin_remembering_face(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_begin_remembering_face", processor, [](ProcessorBackend& backend) -> int32_t {
            backend.beginRememberingFace();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_cancel_remembering_face(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_cancel_remembering_face", processor, [](ProcessorBackend& backend) -> int32_t {
            backend.cancelRememberingFace();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_get_people(
    UFeelProcessor* processor, uint32_t* ids, int32_t capacity, int32_t* count
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_get_people",
        processor,
        count != nullptr && capacity >= 0 && (ids != nullptr || capacity == 0),
        [ids, capacity, count](ProcessorBackend& backend) -> int32_t {
            const auto people = backend.getPeople();
            const auto copied = std::min(people.size(), static_cast<std::size_t>(capacity));
            std::copy_n(people.begin(), copied, ids);
            *count = static_cast<int32_t>(people.size());
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_forget_person(
    UFeelProcessor* processor, uint32_t personId
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_forget_person", processor, [personId](ProcessorBackend& backend) -> int32_t {
            return backend.forgetPerson(personId) ? UFEEL_STATUS_OK : UFEEL_STATUS_INVALID_ARGUMENT;
        }
    );
}

auto ufeel_forget_everyone(
    UFeelProcessor* processor
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_forget_everyone", processor, [](ProcessorBackend& backend) -> int32_t {
            backend.forgetEveryone();
            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_save_people(
    UFeelProcessor* processor, const char* utf8Path
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_save_people",
        processor,
        isNonEmpty(utf8Path),
        [utf8Path](ProcessorBackend& backend) -> int32_t {
            return backend.savePeople(utf8Path) ? UFEEL_STATUS_OK : UFEEL_STATUS_PEOPLE_FILE_FAILED;
        }
    );
}

auto ufeel_load_people(
    UFeelProcessor* processor, const char* utf8Path
) -> int32_t
{
    return guardedFeature<FaceRecognition>(
        "ufeel_load_people",
        processor,
        isNonEmpty(utf8Path),
        [utf8Path](ProcessorBackend& backend) -> int32_t {
            return backend.loadPeople(utf8Path) ? UFEEL_STATUS_OK : UFEEL_STATUS_PEOPLE_FILE_FAILED;
        }
    );
}
}
