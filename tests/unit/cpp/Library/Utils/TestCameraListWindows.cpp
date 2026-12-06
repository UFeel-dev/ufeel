#include "Utils/CameraList.hpp"

#include <gtest/gtest.h>
#include <vector>

TEST(
    CameraListWindowsTest, ListsCamerasWithTheirSymbolicLinksAndCaptureIndexes
)
{
    const auto cameras = listCameras([] -> std::vector<MediaFoundationCamera> {
        return {
            {.symbolicLink = LR"(\\?\usb#vid_046d&pid_085e#brio)",
             .friendlyName = L"Logitech BRIO"},
            {.symbolicLink = LR"(\\?\usb#vid_04f2&pid_b6dd#ir)", .friendlyName = L"IR Camera"},
        };
    });

    ASSERT_EQ(cameras.size(), 2U);
    EXPECT_EQ(cameras.at(0).id, R"(\\?\usb#vid_046d&pid_085e#brio)");
    EXPECT_EQ(cameras.at(0).name, "Logitech BRIO");
    EXPECT_EQ(cameras.at(0).path, "0");
    EXPECT_EQ(cameras.at(1).id, R"(\\?\usb#vid_04f2&pid_b6dd#ir)");
    EXPECT_EQ(cameras.at(1).path, "1");
}

TEST(
    CameraListWindowsTest, ConvertsNamesToUtf8
)
{
    const auto cameras = listCameras([] -> std::vector<MediaFoundationCamera> {
        return {{.symbolicLink = L"link", .friendlyName = L"Cam\u00e9ra avant"}};
    });

    ASSERT_EQ(cameras.size(), 1U);
    EXPECT_EQ(cameras.at(0).name, "Cam\xC3\xA9ra avant");
}

TEST(
    CameraListWindowsTest, FallsBackToTheCaptureIndexWithoutLinkOrName
)
{
    const auto cameras = listCameras([] -> std::vector<MediaFoundationCamera> { return {{}}; });

    ASSERT_EQ(cameras.size(), 1U);
    EXPECT_EQ(cameras.at(0).id, "0");
    EXPECT_EQ(cameras.at(0).name, "0");
    EXPECT_EQ(cameras.at(0).path, "0");
}

TEST(
    CameraListWindowsTest, ReturnsNoCameraWhenNoneIsEnumerated
)
{
    EXPECT_TRUE(listCameras([] -> std::vector<MediaFoundationCamera> { return {}; }).empty());
}
