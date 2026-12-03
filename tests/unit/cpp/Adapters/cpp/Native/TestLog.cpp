#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Native/Error.hpp"
#include "ufeel/Native/Log.hpp"
#include "ufeel/Native/Processor.hpp"

#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <vector>

TEST(
    LogTest, ReceivesTheReasonTheProcessorCannotBeCreated
)
{
    std::vector<std::string> messages;
    ufeel::setLogHandler([&messages](ufeel::LogLevel level, std::string_view message) -> void {
        EXPECT_EQ(level, ufeel::LogLevel::Error);
        messages.emplace_back(message);
    });

    std::string error;
    try
    {
        const ufeel::Processor processor("models", "", ufeel::FrameSource::camera(-1));
    }
    catch (const ufeel::Error& exception)
    {
        error = exception.what();
    }
    ufeel::setLogHandler(nullptr);

    EXPECT_NE(error.find("The camera index is negative"), std::string::npos);
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages.at(0), "ufeel_create failed: The camera index is negative");
}
