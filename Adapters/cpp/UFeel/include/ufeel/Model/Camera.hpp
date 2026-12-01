#ifndef UFEEL_MODEL_CAMERA_HPP
#define UFEEL_MODEL_CAMERA_HPP

#include "ufeel.h"

#include <cstdint>
#include <string>

namespace ufeel
{

enum class CameraFormat : std::uint8_t
{
    Any = UFEEL_CAMERA_FORMAT_ANY,
    Mjpg = UFEEL_CAMERA_FORMAT_MJPG,
    Yuyv = UFEEL_CAMERA_FORMAT_YUYV,
};

struct Camera
{
    std::string id;
    std::string name;
    bool isInfrared = false;
    bool isDefault = false;
};

struct CameraSelection
{
    std::string id;
    int width = 0;
    int height = 0;
    CameraFormat format = CameraFormat::Any;
};

} // namespace ufeel

#endif // UFEEL_MODEL_CAMERA_HPP
