#include "Utils/FrameChecker.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/matx.hpp"
#include "opencv2/core/types.hpp"

#include <gtest/gtest.h>

TEST(
    FrameCheckerTest, HasNoPreviousFrameInitially
)
{
    const FrameChecker<int> checker;

    EXPECT_FALSE(checker.hasPreviousFrame());
    EXPECT_FALSE(checker.isFrameIdentical(cv::Mat(2, 2, CV_8UC1)));
    EXPECT_EQ(checker.getResult(), 0);
}

TEST(
    FrameCheckerTest, DetectsIdenticalFramesAndSnapshotsInput
)
{
    FrameChecker<int> checker;
    cv::Mat frame(2, 2, CV_8UC1, cv::Scalar(7));

    checker.setFrame(frame);
    EXPECT_TRUE(checker.hasPreviousFrame());
    EXPECT_TRUE(checker.isFrameIdentical(frame));
    EXPECT_FALSE(checker.isFrameIdentical(cv::Mat{}));

    frame.setTo(cv::Scalar(9));
    EXPECT_FALSE(checker.isFrameIdentical(frame));
}

TEST(
    FrameCheckerTest, DetectsAChangeAnywhereInARow
)
{
    cv::Mat frame(2, 45, CV_8UC1, cv::Scalar(7));
    FrameChecker<int> checker;
    checker.setFrame(frame);

    for (int column = 0; column < frame.cols; ++column)
    {
        frame.at<unsigned char>(1, column) = 8;
        EXPECT_FALSE(checker.isFrameIdentical(frame)) << column;
        frame.at<unsigned char>(1, column) = 7;
    }
    EXPECT_TRUE(checker.isFrameIdentical(frame));
}

TEST(
    FrameCheckerTest, DetectsPixelSizeAndTypeChanges
)
{
    FrameChecker<int> checker;
    checker.setFrame(cv::Mat(2, 2, CV_8UC1, cv::Scalar(7)));

    EXPECT_FALSE(checker.isFrameIdentical(cv::Mat(3, 2, CV_8UC1, cv::Scalar(7))));
    EXPECT_FALSE(checker.isFrameIdentical(cv::Mat(2, 2, CV_8UC3, cv::Scalar(7))));
    EXPECT_FALSE(checker.isFrameIdentical(cv::Mat{}));
}

TEST(
    FrameCheckerTest, EmptyFrameClearsPreviousFrame
)
{
    FrameChecker<int> checker;
    checker.setFrame(cv::Mat(2, 2, CV_8UC1, cv::Scalar(7)));

    checker.setFrame(cv::Mat{});

    EXPECT_FALSE(checker.hasPreviousFrame());
    EXPECT_FALSE(checker.isFrameIdentical(cv::Mat(2, 2, CV_8UC1, cv::Scalar(7))));
}

TEST(
    FrameCheckerTest, StoresAndReplacesAssociatedResult
)
{
    FrameChecker<int> checker;

    checker.setResult(42);
    EXPECT_EQ(checker.getResult(), 42);

    checker.setResult(84);
    EXPECT_EQ(checker.getResult(), 84);
}

TEST(
    FrameCheckerTest, ComparesOnlyTheVisiblePixelsOfRegions
)
{
    FrameChecker<int> checker;
    const cv::Mat first(4, 5, CV_8UC3, cv::Scalar(1, 2, 3));
    const cv::Mat second(4, 5, CV_8UC3, cv::Scalar(9, 9, 9));
    first(cv::Rect(0, 0, 3, 3)).setTo(cv::Scalar(5, 6, 7));
    second(cv::Rect(1, 1, 3, 3)).setTo(cv::Scalar(5, 6, 7));

    checker.setFrame(first(cv::Rect(0, 0, 3, 3)));

    EXPECT_TRUE(checker.isFrameIdentical(second(cv::Rect(1, 1, 3, 3))));
}

TEST(
    FrameCheckerTest, DetectsAChangeInTheLastByteOfARow
)
{
    FrameChecker<int> checker;
    cv::Mat frame(3, 3, CV_8UC3, cv::Scalar(4, 4, 4));
    checker.setFrame(frame);

    frame.at<cv::Vec3b>(1, 2) = cv::Vec3b(4, 4, 5);

    EXPECT_FALSE(checker.isFrameIdentical(frame));
}
