#include "ufeel.h"
#include "ufeel/Model/Status.hpp"

#include <cstddef>
#include <gtest/gtest.h>
#include <set>
#include <string_view>

TEST(
    StatusTest, NamesStatuses
)
{
    EXPECT_EQ(ufeel::toString(ufeel::Status::Ok), "Ok");
    EXPECT_EQ(ufeel::toString(ufeel::Status::InvalidFrame), "InvalidFrame");
    EXPECT_EQ(ufeel::toString(ufeel::Status::UnsupportedFeature), "UnsupportedFeature");
    EXPECT_EQ(ufeel::toString(ufeel::Status::EmotionCalibrationFailed), "EmotionCalibrationFailed");
    EXPECT_EQ(ufeel::toString(ufeel::Status::EmotionProfileFailed), "EmotionProfileFailed");
}

TEST(
    StatusTest, DescribesStatuses
)
{
    EXPECT_EQ(ufeel::describe(ufeel::Status::InvalidFrame), "The frame is unavailable or invalid.");
    EXPECT_EQ(
        ufeel::describe(ufeel::Status::UnsupportedFeature),
        "The feature is not built into this library."
    );
    EXPECT_EQ(
        ufeel::describe(ufeel::Status::EmotionCalibrationFailed), "Emotion calibration failed."
    );
    EXPECT_EQ(
        ufeel::describe(ufeel::Status::EmotionProfileFailed),
        "The emotion calibration profile operation failed."
    );
}

TEST(
    StatusTest, HandlesUnknownStatuses
)
{
    const auto unknown = static_cast<ufeel::Status>(200);

    EXPECT_EQ(ufeel::toString(unknown), "Unknown");
    EXPECT_EQ(ufeel::describe(unknown), "An unknown native-library error occurred.");
}

TEST(
    StatusTest, NamesAndDescribesEveryStatusDistinctly
)
{
    std::set<std::string_view> names;
    std::set<std::string_view> descriptions;
    for (int value = UFEEL_STATUS_OK; value <= UFEEL_STATUS_CAMERA_UNAVAILABLE; ++value)
    {
        const auto status = static_cast<ufeel::Status>(value);
        names.insert(ufeel::toString(status));
        descriptions.insert(ufeel::describe(status));
    }

    constexpr auto kStatusCount = static_cast<std::size_t>(UFEEL_STATUS_CAMERA_UNAVAILABLE) + 1;
    EXPECT_EQ(names.size(), kStatusCount);
    EXPECT_FALSE(names.contains("Unknown"));
    EXPECT_EQ(descriptions.size(), kStatusCount);
    EXPECT_FALSE(descriptions.contains("An unknown native-library error occurred."));
}
