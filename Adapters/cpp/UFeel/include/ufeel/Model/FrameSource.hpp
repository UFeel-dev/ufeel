#ifndef UFEEL_MODEL_FRAMESOURCE_HPP
#define UFEEL_MODEL_FRAMESOURCE_HPP

#include <cstdint>
#include <filesystem>

namespace ufeel
{

enum class FrameSourceKind : std::uint8_t
{
    Camera,
    VideoFile,
    External,
};

/** External frames come from Session::submitFrame() or Processor::setFrame(). */
struct FrameSource
{
    FrameSourceKind kind = FrameSourceKind::Camera;
    int cameraIndex = 0;
    std::filesystem::path videoPath;
    bool loop = true;

    [[nodiscard]] static auto camera(
        int index = 0
    ) -> FrameSource
    {
        return {.kind = FrameSourceKind::Camera, .cameraIndex = index};
    }

    [[nodiscard]] static auto videoFile(
        std::filesystem::path path, bool loop = true
    ) -> FrameSource
    {
        return {.kind = FrameSourceKind::VideoFile, .videoPath = std::move(path), .loop = loop};
    }

    [[nodiscard]] static auto external() -> FrameSource
    {
        return {.kind = FrameSourceKind::External};
    }
};

} // namespace ufeel

#endif // UFEEL_MODEL_FRAMESOURCE_HPP
