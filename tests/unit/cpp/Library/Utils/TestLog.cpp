#include "Utils/Log.hpp"

#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

TEST(
    LogTest, SendsMessagesToTheHandlerUntilItIsCleared
)
{
    std::vector<std::pair<LogLevel, std::string>> messages;
    setLogHandler([&messages](LogLevel level, std::string_view message) -> void {
        messages.emplace_back(level, message);
    });

    logMessage(LogLevel::Warning, "first");
    setLogHandler(nullptr);
    logMessage(LogLevel::Error, "second");

    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages.at(0).first, LogLevel::Warning);
    EXPECT_EQ(messages.at(0).second, "first");
}

TEST(
    LogTest, SurvivesAThrowingHandler
)
{
    setLogHandler([](LogLevel, std::string_view) -> void { throw std::runtime_error("failure"); });

    EXPECT_NO_THROW(logMessage(LogLevel::Info, "message"));

    setLogHandler(nullptr);
}
