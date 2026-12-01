#include "ufeel.h"

#include <cstdint>
#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace
{

struct LoggedMessage
{
    int32_t level;
    std::string text;
};

void record(
    int32_t level, const char* message, void* userData
)
{
    static_cast<std::vector<LoggedMessage>*>(userData)->push_back(
        {.level = level, .text = message}
    );
}

auto createWithCamera(
    int32_t cameraIndex
) -> UFeelProcessor*
{
    const UFeelFrameSource source{
        .kind = UFEEL_FRAME_SOURCE_CAMERA,
        .cameraIndex = cameraIndex,
        .utf8VideoPath = nullptr,
        .loop = 0,
    };
    return ufeel_create("models", nullptr, &source);
}

} // namespace

TEST(
    LoggingTest, ExplainsWhyCreateFailed
)
{
    EXPECT_EQ(ufeel_create(nullptr, nullptr, nullptr), nullptr);
    EXPECT_STREQ(ufeel_get_create_error(), "The model directory is empty");

    EXPECT_EQ(createWithCamera(-1), nullptr);
    EXPECT_STREQ(ufeel_get_create_error(), "The camera index is negative");
}

TEST(
    LoggingTest, SendsMessagesToTheCallbackUntilItIsCleared
)
{
    std::vector<LoggedMessage> messages;
    ufeel_set_log_callback(&record, &messages);

    EXPECT_EQ(createWithCamera(-1), nullptr);
    ufeel_set_log_callback(nullptr, nullptr);
    EXPECT_EQ(createWithCamera(-1), nullptr);

    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages.at(0).level, UFEEL_LOG_LEVEL_ERROR);
    EXPECT_EQ(messages.at(0).text, "ufeel_create failed: The camera index is negative");
}
