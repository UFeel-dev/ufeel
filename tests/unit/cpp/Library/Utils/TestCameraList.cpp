#include "Adapters/cpp/TestSupport/TemporaryDirectory.hpp"
#include "Utils/CameraList.hpp"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <optional>
#include <string>

namespace
{

auto probe(
    const std::string& path
) -> std::optional<CameraProbe>
{
    if (path.ends_with("video1"))
    {
        return CameraProbe{.name = "Webcam", .capture = false};
    }
    if (path.ends_with("video2"))
    {
        return CameraProbe{.name = "IR Camera", .capture = true, .infrared = true};
    }
    return CameraProbe{.name = "Webcam", .capture = true};
}

void touch(
    const std::filesystem::path& path
)
{
    const std::ofstream file(path);
}

} // namespace

TEST(
    CameraListTest, ListsCaptureDevicesWithStableIds
)
{
    const TemporaryDirectory devices;
    for (const char* node : {"video0", "video1", "video2", "video10", "vhci"})
    {
        touch(devices.path() / node);
    }
    std::filesystem::create_directories(devices.path() / "v4l" / "by-id");
    std::filesystem::create_directories(devices.path() / "v4l" / "by-path");
    std::filesystem::create_symlink(
        devices.path() / "video0", devices.path() / "v4l" / "by-id" / "usb-Webcam-video-index0"
    );
    std::filesystem::create_symlink(
        devices.path() / "video0", devices.path() / "v4l" / "by-path" / "pci-usb-0:1-video-index0"
    );
    std::filesystem::create_symlink(
        devices.path() / "video2", devices.path() / "v4l" / "by-path" / "pci-usb-0:2-video-index0"
    );

    const auto cameras = listCameras(devices.path(), probe);

    ASSERT_EQ(cameras.size(), 3U);
    EXPECT_EQ(
        cameras.at(0).id, (devices.path() / "v4l" / "by-id" / "usb-Webcam-video-index0").string()
    );
    EXPECT_EQ(cameras.at(0).path, (devices.path() / "video0").string());
    EXPECT_FALSE(cameras.at(0).infrared);
    EXPECT_EQ(
        cameras.at(1).id, (devices.path() / "v4l" / "by-path" / "pci-usb-0:2-video-index0").string()
    );
    EXPECT_TRUE(cameras.at(1).infrared);
    EXPECT_EQ(cameras.at(2).id, (devices.path() / "video10").string());
}

TEST(
    CameraListTest, IsEmptyWithoutVideoDevices
)
{
    const TemporaryDirectory devices;

    EXPECT_TRUE(listCameras(devices.path(), probe).empty());
}
