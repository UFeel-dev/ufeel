#include "Utils/VideoFileReader.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "opencv2/imgcodecs.hpp"
#include "opencv2/videoio.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <string>

namespace
{

auto writeSequence(
    const std::string& name = "frame_%03d.png"
) -> std::string
{
    const std::filesystem::path directory =
        std::filesystem::path(testing::TempDir()) /
        (std::string("ufeel-video-file-reader-") +
         testing::UnitTest::GetInstance()->current_test_info()->name());
    std::filesystem::create_directories(directory);
    cv::imwrite((directory / "frame_000.png").string(), cv::Mat(4, 4, CV_8UC3, cv::Scalar::all(0)));
    cv::imwrite(
        (directory / "frame_001.png").string(), cv::Mat(4, 4, CV_8UC3, cv::Scalar::all(255))
    );
    return (directory / name).string();
}

auto readPixel(
    VideoFileReader& reader
) -> int
{
    cv::Mat frame;
    if (!reader.grab() || !reader.retrieve(frame))
    {
        return -1;
    }
    return frame.at<std::uint8_t>(0, 0);
}

void makeFramesLastForYears(
    const std::string& path
)
{
    constexpr std::size_t scaleOffset = 28;
    std::fstream file(path, std::ios::in | std::ios::out | std::ios::binary);
    std::string header(512, '\0');
    file.read(header.data(), static_cast<std::streamsize>(header.size()));
    const auto stream = header.find("strh");
    ASSERT_NE(stream, std::string::npos);
    file.clear();
    file.seekp(static_cast<std::streamoff>(stream + scaleOffset));
    file.write("\xFF\xFF\xFF\x7F", 4);
}

} // namespace

TEST(
    VideoFileReaderTest, LoopsBackToTheFirstFrame
)
{
    VideoFileReader reader(writeSequence(), true);

    EXPECT_EQ(readPixel(reader), 0);
    EXPECT_EQ(readPixel(reader), 255);
    EXPECT_EQ(readPixel(reader), 0);
}

TEST(
    VideoFileReaderTest, StopsAtTheEndWithoutLoop
)
{
    VideoFileReader reader(writeSequence(), false);

    EXPECT_EQ(readPixel(reader), 0);
    EXPECT_EQ(readPixel(reader), 255);
    EXPECT_EQ(readPixel(reader), -1);
}

TEST(
    VideoFileReaderTest, OpensASequenceFromItsFirstImage
)
{
    VideoFileReader reader(writeSequence("frame_000.png"), false);

    EXPECT_EQ(readPixel(reader), 0);
    EXPECT_EQ(readPixel(reader), 255);
}

TEST(
    VideoFileReaderTest, PlaysASequenceAt30FramesPerSecond
)
{
    VideoFileReader const reader(writeSequence(), true);

    EXPECT_NEAR(std::chrono::duration<double>(reader.framePeriod()).count(), 1.0 / 30.0, 1e-6);
}

TEST(
    VideoFileReaderTest, SkipsFramesWithoutDecodingThem
)
{
    VideoFileReader reader(writeSequence(), false);

    EXPECT_TRUE(reader.grab());
    EXPECT_EQ(readPixel(reader), 255);
}

TEST(
    VideoFileReaderTest, OpensAVideoWhosePathHoldsAPercentSign
)
{
    const auto directory = std::filesystem::path(writeSequence()).parent_path() / "50%";
    std::filesystem::create_directories(directory);
    const auto path = (directory / "clip.avi").string();
    cv::VideoWriter writer(
        path, cv::CAP_OPENCV_MJPEG, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 30.0, {16, 16}
    );
    ASSERT_TRUE(writer.isOpened());
    writer.write(cv::Mat(16, 16, CV_8UC3, cv::Scalar::all(255)));
    writer.release();

    VideoFileReader reader(path, false);

    EXPECT_GT(readPixel(reader), 200);
}

TEST(
    VideoFileReaderTest, PlaysAVideoWithAnImpossibleFrameRateAtTheUsualSpeed
)
{
    const auto path = (std::filesystem::path(writeSequence()).parent_path() / "slow.avi").string();
    cv::VideoWriter writer(
        path, cv::CAP_OPENCV_MJPEG, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 30.0, {16, 16}
    );
    ASSERT_TRUE(writer.isOpened());
    writer.write(cv::Mat(16, 16, CV_8UC3, cv::Scalar::all(255)));
    writer.write(cv::Mat(16, 16, CV_8UC3, cv::Scalar::all(255)));
    writer.release();
    makeFramesLastForYears(path);
    VideoFileReader reader(path, false);

    const auto start = std::chrono::steady_clock::now();
    EXPECT_TRUE(reader.grab());
    EXPECT_TRUE(reader.grab());

    EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(2));
}
