#include "Utils/CameraList.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <fcntl.h>
#include <filesystem>
#include <linux/videodev2.h>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <sys/ioctl.h>
#include <system_error>
#include <unistd.h>
#include <utility>
#include <vector>

namespace
{

constexpr std::string_view kVideoPrefix = "video";

class Descriptor
{
public:

    explicit Descriptor(
        const std::string& path
    )
        : fd_(::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC))
    {
    }

    ~Descriptor()
    {
        if (fd_ >= 0)
        {
            ::close(fd_);
        }
    }

    Descriptor(const Descriptor&) = delete;
    auto operator=(const Descriptor&) -> Descriptor& = delete;
    Descriptor(Descriptor&&) = delete;
    auto operator=(Descriptor&&) -> Descriptor& = delete;

    [[nodiscard]] auto get() const -> int
    {
        return fd_;
    }

private:

    int fd_;
};

constexpr auto isGrey(
    std::uint32_t format
) -> bool
{
    return format == V4L2_PIX_FMT_GREY || format == V4L2_PIX_FMT_Y10 ||
           format == V4L2_PIX_FMT_Y12 || format == V4L2_PIX_FMT_Y16;
}

auto videoNumber(
    std::string_view name
) -> std::optional<int>
{
    if (!name.starts_with(kVideoPrefix))
    {
        return std::nullopt;
    }
    name.remove_prefix(kVideoPrefix.size());
    int number = 0;
    const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), number);
    if (error != std::errc{} || end != name.data() + name.size())
    {
        return std::nullopt;
    }
    return number;
}

void addLinks(
    const std::filesystem::path& directory, std::map<std::string, std::string>& ids
)
{
    std::error_code error;
    std::vector<std::filesystem::path> links;
    for (const auto& entry : std::filesystem::directory_iterator(directory, error))
    {
        if (entry.is_symlink(error))
        {
            links.push_back(entry.path());
        }
    }
    std::ranges::sort(links);

    for (const auto& link : links)
    {
        const auto target = std::filesystem::canonical(link, error);
        if (!error)
        {
            ids.try_emplace(target.string(), link.string());
        }
    }
}

} // namespace

auto cameraIndexPath(
    int index
) -> std::string
{
    return "/dev/video" + std::to_string(index);
}

auto probeV4l2Camera(
    const std::string& path
) -> std::optional<CameraProbe>
{
    const Descriptor device(path);
    if (device.get() < 0)
    {
        return std::nullopt;
    }

    v4l2_capability capability{};
    if (::ioctl(device.get(), VIDIOC_QUERYCAP, &capability) < 0)
    {
        return std::nullopt;
    }

    const std::uint32_t caps = (capability.capabilities & V4L2_CAP_DEVICE_CAPS) != 0U
                                   ? capability.device_caps
                                   : capability.capabilities;

    bool anyFormat = false;
    bool colorFormat = false;
    v4l2_fmtdesc format{};
    format.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    while (::ioctl(device.get(), VIDIOC_ENUM_FMT, &format) == 0)
    {
        anyFormat = true;
        colorFormat = colorFormat || !isGrey(format.pixelformat);
        ++format.index;
    }

    const std::string_view card(
        reinterpret_cast<const char*>(capability.card), sizeof(capability.card)
    );
    return CameraProbe{
        .name = std::string(card.substr(0, card.find('\0'))),
        .capture = (caps & V4L2_CAP_VIDEO_CAPTURE) != 0U,
        .infrared = anyFormat && !colorFormat,
    };
}

auto listCameras(
    const std::filesystem::path& devices, const CameraProber& probe
) -> std::vector<CameraInfo>
{
    std::error_code error;
    std::vector<std::pair<int, std::filesystem::path>> nodes;
    for (const auto& entry : std::filesystem::directory_iterator(devices, error))
    {
        if (const auto number = videoNumber(entry.path().filename().string()))
        {
            nodes.emplace_back(*number, entry.path());
        }
    }
    std::ranges::sort(nodes);

    std::map<std::string, std::string> ids;
    addLinks(devices / "v4l" / "by-id", ids);
    addLinks(devices / "v4l" / "by-path", ids);

    std::vector<CameraInfo> cameras;
    for (const auto& [number, node] : nodes)
    {
        const std::string path = node.string();
        const auto found = probe(path);
        if (!found || !found->capture)
        {
            continue;
        }

        const auto canonical = std::filesystem::canonical(node, error);
        const auto id = error ? ids.end() : ids.find(canonical.string());
        cameras.push_back({
            .id = id != ids.end() ? id->second : path,
            .name = found->name.empty() ? path : found->name,
            .path = path,
            .infrared = found->infrared,
        });
    }
    return cameras;
}
