#ifndef UTILS_FRAMESOURCE_HPP
#define UTILS_FRAMESOURCE_HPP

#include <cstdint>
#include <string>

enum class FrameSourceKind : std::uint8_t
{
    Camera,
    VideoFile,
    External,
};

struct FrameSource
{
    FrameSourceKind kind = FrameSourceKind::Camera;
    int cameraIndex = 0;
    std::string videoPath;
    bool loop = true;
};

#endif // UTILS_FRAMESOURCE_HPP
