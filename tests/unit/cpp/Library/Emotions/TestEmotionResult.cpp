#include "Emotions/EmotionResult.hpp"

#include <gtest/gtest.h>

TEST(
    EmotionResultTest, ReportsAFaceOnlyWhenOneWasDetected
)
{
    EXPECT_TRUE(
        (EmotionResult{.status = EmotionStatus::Valid, .emotions = {{"happy", 0.9F}}}.facePresent())
    );
    EXPECT_TRUE((EmotionResult{.status = EmotionStatus::NoEmotion}.facePresent()));
    EXPECT_FALSE((EmotionResult{.status = EmotionStatus::FaceUnavailable}.facePresent()));
    EXPECT_FALSE((EmotionResult{.status = EmotionStatus::FrameUnavailable}.facePresent()));
}
