#include "EyeTracking/EyeGazeDirection.hpp"

#include <chrono>
#include <gtest/gtest.h>

namespace
{

using Clock = EyeGazeDirection::Clock;

constexpr auto FRAME = std::chrono::milliseconds(33);

class Feed
{
public:

    auto operator()(
        EyeGazeSample sample, int frames = 1
    ) -> EyeGazeDirectionOutput
    {
        EyeGazeDirectionOutput output;
        for (int frame = 0; frame < frames; ++frame)
        {
            now += FRAME;
            output = direction.update(sample, now);
        }
        return output;
    }

    EyeGazeDirection direction;
    Clock::time_point now;
};

auto gaze(
    double x, double y
) -> EyeGazeSample
{
    return {
        .gazeX = x * EyeGazeDirection::GAZE_RANGE_X,
        .gazeY = y * EyeGazeDirection::GAZE_RANGE_Y,
    };
}

} // namespace

TEST(
    EyeGazeDirectionTest, ReportsDirectionsRelativeToTheLearnedNeutralPose
)
{
    Feed feed;
    auto output = feed(gaze(0.3, 0.2), 60);
    EXPECT_NEAR(output.x, 0.0F, 0.01F);
    EXPECT_EQ(output.horizontal, 0);
    EXPECT_EQ(output.vertical, 0);

    output = feed(gaze(1.3, 0.2), 40);
    EXPECT_NEAR(output.x, 1.0F, 0.05F);
    EXPECT_EQ(output.horizontal, 1);

    output = feed(gaze(0.3, -0.8), 40);
    EXPECT_EQ(output.horizontal, 0);
    EXPECT_EQ(output.vertical, -1);
}

TEST(
    EyeGazeDirectionTest, KeepsDirectionUntilGazeFallsBelowTheExitThreshold
)
{
    Feed feed;
    feed(gaze(0.0, 0.0), 120);

    EXPECT_EQ(feed(gaze(-0.8, 0.0), 30).horizontal, -1);
    EXPECT_EQ(feed(gaze(-0.4, 0.0), 30).horizontal, -1);
    EXPECT_EQ(feed(gaze(-0.1, 0.0), 30).horizontal, 0);
    EXPECT_EQ(feed(gaze(-0.4, 0.0), 30).horizontal, 0);
}

TEST(
    EyeGazeDirectionTest, SmoothsSingleFrameJitter
)
{
    Feed feed;
    feed(gaze(0.0, 0.0), 60);

    auto const output = feed(gaze(1.0, 0.0));
    EXPECT_LT(output.x, 0.5F);
    EXPECT_EQ(output.horizontal, 0);
}

TEST(
    EyeGazeDirectionTest, KeepsAHeldLookButRecoversFromAWrongStart
)
{
    constexpr int second = 30;
    Feed feed;
    feed(gaze(0.0, 0.0), 10 * second);
    EXPECT_GT(feed(gaze(0.7, 0.0), 30 * second).x, 0.65F);

    feed.direction.resetNeutral();
    feed(gaze(0.7, 0.0), 2 * second);
    EXPECT_LT(feed(gaze(0.0, 0.0), second).x, -0.6F);
    EXPECT_NEAR(feed(gaze(0.0, 0.0), 30 * second).x, 0.0F, 0.05F);
}

TEST(
    EyeGazeDirectionTest, MapsTheCalibratedScreenPosition
)
{
    EyeGazeDirection direction;
    auto output = direction.updateFromScreen({0.75F, 0.5F});
    EXPECT_FLOAT_EQ(output.x, 0.5F);
    EXPECT_FLOAT_EQ(output.y, 0.0F);
    EXPECT_EQ(output.horizontal, 0);

    output = direction.updateFromScreen({1.0F, 0.0F});
    EXPECT_FLOAT_EQ(output.x, 1.0F);
    EXPECT_FLOAT_EQ(output.y, -1.0F);
    EXPECT_EQ(output.horizontal, 1);
    EXPECT_EQ(output.vertical, -1);
}

TEST(
    EyeGazeDirectionTest, HeadWeightAddsHeadRotation
)
{
    Feed feed;
    feed({}, 60);
    EyeGazeSample const turned{.headX = EyeGazeDirection::HEAD_RANGE_X};

    EXPECT_EQ(feed(turned, 30).horizontal, 0);

    feed.direction.resetMotion();
    feed.direction.setHeadWeight(1.0);
    EXPECT_EQ(feed(turned, 30).horizontal, 1);

    feed.direction.setHeadWeight(5.0);
    EXPECT_DOUBLE_EQ(feed.direction.headWeight(), 1.0);
}
