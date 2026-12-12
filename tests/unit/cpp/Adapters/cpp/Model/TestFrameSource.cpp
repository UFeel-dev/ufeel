#include "ufeel/Model/FrameSource.hpp"

#include <gtest/gtest.h>

TEST(
    FrameSourceTest, DescribesEachKindOfSource
)
{
    const auto video = ufeel::FrameSource::videoFile("clip.avi", false);
    EXPECT_EQ(video.kind, ufeel::FrameSourceKind::VideoFile);
    EXPECT_EQ(video.videoPath, "clip.avi");
    EXPECT_FALSE(video.loop);
    EXPECT_EQ(ufeel::FrameSource::external().kind, ufeel::FrameSourceKind::External);
    EXPECT_EQ(ufeel::FrameSource::camera(2).cameraIndex, 2);
}
