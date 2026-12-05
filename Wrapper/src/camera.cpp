#include "Utils/CameraList.hpp"
#include "internal/ErrorHandling.hpp"
#include "internal/UFeelProcessor.hpp" // IWYU pragma: keep
#include "ufeel.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string>

using ufeel::internal::guarded;
using ufeel::internal::guardedVoid;
using ufeel::internal::toUFeelStatus;

namespace
{

void clearCamerasPayload(
    UFeelCamerasResult& result
)
{
    if (result.cameras != nullptr)
    {
        for (auto& camera : std::span(result.cameras, static_cast<std::size_t>(result.count)))
        {
            std::free(camera.id);
            std::free(camera.name);
        }
        delete[] result.cameras;
    }

    result = {};
}

constexpr auto toCameraFormat(
    int32_t format
) -> std::optional<CameraFormat>
{
    switch (format)
    {
    case UFEEL_CAMERA_FORMAT_ANY:
        return CameraFormat::Any;
    case UFEEL_CAMERA_FORMAT_MJPG:
        return CameraFormat::Mjpg;
    case UFEEL_CAMERA_FORMAT_YUYV:
        return CameraFormat::Yuyv;
    default:
        return std::nullopt;
    }
}

} // namespace

extern "C" {

auto ufeel_get_cameras_result(
    UFeelProcessor* processor, UFeelCamerasResult* result
) -> int32_t
{
    return guarded(
        "ufeel_get_cameras_result",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, result] -> int32_t {
            if (result == nullptr)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }
            clearCamerasPayload(*result);
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            const auto cameras = processor->processor->cameras();
            if (cameras.empty())
            {
                return UFEEL_STATUS_OK;
            }
            if (cameras.size() > static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
            {
                return UFEEL_STATUS_INTERNAL_ERROR;
            }

            result->cameras = processor->allocator->allocateCameras(cameras.size());
            if (result->cameras == nullptr)
            {
                return UFEEL_STATUS_INTERNAL_ERROR;
            }
            result->count = static_cast<int32_t>(cameras.size());

            auto camera = cameras.begin();
            for (auto& output : std::span(result->cameras, cameras.size()))
            {
                output.id = processor->allocator->duplicateString(camera->id);
                output.name = processor->allocator->duplicateString(camera->name);
                if (output.id == nullptr || output.name == nullptr)
                {
                    clearCamerasPayload(*result);
                    return UFEEL_STATUS_INTERNAL_ERROR;
                }
                output.isInfrared = camera->infrared ? 1 : 0;
                output.isDefault = camera->isDefault ? 1 : 0;
                ++camera;
            }

            return UFEEL_STATUS_OK;
        }
    );
}

auto ufeel_select_camera(
    UFeelProcessor* processor, const char* utf8Id, int32_t width, int32_t height, int32_t format
) -> int32_t
{
    return guarded(
        "ufeel_select_camera",
        int32_t{UFEEL_STATUS_INTERNAL_ERROR},
        [processor, utf8Id, width, height, format] -> int32_t {
            if (processor == nullptr)
            {
                return UFEEL_STATUS_INVALID_PROCESSOR;
            }

            const auto cameraFormat = toCameraFormat(format);
            if (!cameraFormat)
            {
                return UFEEL_STATUS_INVALID_ARGUMENT;
            }

            return toUFeelStatus(processor->processor->selectCamera(
                utf8Id != nullptr ? utf8Id : std::string(), width, height, *cameraFormat
            ));
        }
    );
}

auto ufeel_create_cameras_result() -> UFeelCamerasResult*
{
    return guarded(
        "ufeel_create_cameras_result",
        static_cast<UFeelCamerasResult*>(nullptr),
        [] -> UFeelCamerasResult* { return new UFeelCamerasResult{}; }
    );
}

void ufeel_free_cameras_result(
    UFeelCamerasResult* cameras
)
{
    guardedVoid("ufeel_free_cameras_result", [cameras] -> void {
        if (cameras == nullptr)
        {
            return;
        }
        clearCamerasPayload(*cameras);
        delete cameras;
    });
}
}
