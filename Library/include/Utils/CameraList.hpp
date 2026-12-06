#ifndef UTILS_CAMERALIST_HPP
#define UTILS_CAMERALIST_HPP

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

enum class CameraFormat : std::uint8_t
{
    Any,
    Mjpg,
    Yuyv,
};

struct CameraSettings
{
    int index = 0;
    std::string path;
    int width = 0;
    int height = 0;
    CameraFormat format = CameraFormat::Any;
};

struct CameraInfo
{
    std::string id;
    std::string name;
    std::string path;
    bool infrared = false;
    bool isDefault = false;
};

struct CameraProbe
{
    std::string name;
    bool capture = false;
    bool infrared = false;
};

[[nodiscard]] auto cameraIndexPath(int index) -> std::string;

#ifdef _WIN32
struct MediaFoundationCamera
{
    std::wstring symbolicLink;
    std::wstring friendlyName;
};

using CameraEnumerator = std::function<std::vector<MediaFoundationCamera>()>;

[[nodiscard]] auto enumerateMediaFoundationCameras() -> std::vector<MediaFoundationCamera>;

[[nodiscard]] auto listCameras(const CameraEnumerator& enumerate = enumerateMediaFoundationCameras)
    -> std::vector<CameraInfo>;
#else
using CameraProber = std::function<std::optional<CameraProbe>(const std::string& path)>;

[[nodiscard]] auto probeV4l2Camera(const std::string& path) -> std::optional<CameraProbe>;

/** Ids are the /dev/v4l/by-id links, else the by-path links, else the device path. */
[[nodiscard]] auto listCameras(
    const std::filesystem::path& devices = "/dev", const CameraProber& probe = probeV4l2Camera
) -> std::vector<CameraInfo>;
#endif

#endif // UTILS_CAMERALIST_HPP
