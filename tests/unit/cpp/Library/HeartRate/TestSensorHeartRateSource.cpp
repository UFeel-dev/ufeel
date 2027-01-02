#include "HeartRate/SensorHeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Library/HeartRate/TestSupport/HeartRateTestHelpers.hpp"
#include "Library/HeartRate/TestSupport/LocalHttpServer.hpp"
#include "Utils/Log.hpp"
#ifndef _WIN32
#include "Library/TestSupport/EnvironmentVariable.hpp"
#endif

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{

constexpr auto kSeveralPolls = std::chrono::milliseconds(700);

struct LogEntry
{
    LogLevel level;
    std::string message;
};

class LogRecorder
{
public:

    LogRecorder()
    {
        setLogHandler([this](LogLevel level, std::string_view message) -> void {
            const std::scoped_lock lock(mutex_);
            entries_.push_back({.level = level, .message = std::string(message)});
        });
    }

    LogRecorder(const LogRecorder&) = delete;
    LogRecorder(LogRecorder&&) = delete;
    auto operator=(const LogRecorder&) -> LogRecorder& = delete;
    auto operator=(LogRecorder&&) -> LogRecorder& = delete;

    ~LogRecorder()
    {
        setLogHandler({});
    }

    [[nodiscard]] auto count() const -> std::size_t
    {
        const std::scoped_lock lock(mutex_);
        return entries_.size();
    }

    [[nodiscard]] auto count(
        LogLevel level, std::string_view text
    ) const -> int
    {
        const std::scoped_lock lock(mutex_);
        int found = 0;
        for (const auto& entry : entries_)
        {
            found += entry.level == level && entry.message.contains(text) ? 1 : 0;
        }
        return found;
    }

    [[nodiscard]] auto waitFor(
        LogLevel level, std::string_view text
    ) const -> bool
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (count(level, text) == 0 && std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return count(level, text) > 0;
    }

private:

    mutable std::mutex mutex_;
    std::vector<LogEntry> entries_;
};

} // namespace

TEST(
    SensorHeartRateSourceTest, ReadsBpmFromSuccessfulJsonResponse
)
{
    const LocalHttpServer server(200, R"({"bpm": 72})");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());

    const auto result = waitForHeartRate(source, HeartRateStatus::Valid, 72);

    EXPECT_EQ(result.bpm, 72U);
    EXPECT_EQ(result.status, HeartRateStatus::Valid);
}

TEST(
    SensorHeartRateSourceTest, ReturnsRequestFailedForHttpError
)
{
    const LocalHttpServer server(503, R"({"error": "unavailable"})");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());

    const auto result = waitForHeartRate(source, HeartRateStatus::RequestFailed);

    EXPECT_EQ(result.bpm, 0U);
    EXPECT_EQ(result.status, HeartRateStatus::RequestFailed);
}

TEST(
    SensorHeartRateSourceTest, ReturnsRequestFailedWhenServerCannotBeReached
)
{
    const SensorHeartRateSource source("http://127.0.0.1:1");

    const auto result = waitForHeartRate(source, HeartRateStatus::RequestFailed);

    EXPECT_EQ(result.bpm, 0U);
    EXPECT_EQ(result.status, HeartRateStatus::RequestFailed);
}

TEST(
    SensorHeartRateSourceTest, ReturnsJsonParseErrorForMalformedJson
)
{
    const LocalHttpServer server(200, R"({"bpm": )");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());

    const auto result = waitForHeartRate(source, HeartRateStatus::JsonParseError);

    EXPECT_EQ(result.bpm, 0U);
    EXPECT_EQ(result.status, HeartRateStatus::JsonParseError);
}

TEST(
    SensorHeartRateSourceTest, ReturnsJsonParseOutOfRangeWhenBpmIsMissing
)
{
    const LocalHttpServer server(200, R"({"heart_rate": 72})");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());

    const auto result = waitForHeartRate(source, HeartRateStatus::JsonParseOutOfRange);

    EXPECT_EQ(result.bpm, 0U);
    EXPECT_EQ(result.status, HeartRateStatus::JsonParseOutOfRange);
}

TEST(
    SensorHeartRateSourceTest, RejectsABpmOutsideTheBounds
)
{
    for (const std::string bpm : {"900", "251", "19", "5", "0", "-5", "4294967368"})
    {
        const LocalHttpServer server(200, R"({"bpm": )" + bpm + "}");
        ASSERT_TRUE(server.isReady());
        const SensorHeartRateSource source(server.url());

        const auto result = waitForHeartRate(source, HeartRateStatus::JsonParseOutOfRange);

        EXPECT_EQ(result.bpm, 0U) << bpm;
        EXPECT_EQ(result.status, HeartRateStatus::JsonParseOutOfRange) << bpm;
    }
}

TEST(
    SensorHeartRateSourceTest, AcceptsTheBounds
)
{
    for (const std::uint32_t bpm : {20U, 250U})
    {
        const LocalHttpServer server(200, R"({"bpm": )" + std::to_string(bpm) + "}");
        ASSERT_TRUE(server.isReady());
        const SensorHeartRateSource source(server.url());

        EXPECT_EQ(waitForHeartRate(source, HeartRateStatus::Valid, bpm).bpm, bpm);
    }
}

TEST(
    SensorHeartRateSourceTest, ReturnsJsonParseErrorWhenBpmHasWrongType
)
{
    const LocalHttpServer server(200, R"({"bpm": "72"})");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());

    const auto result = waitForHeartRate(source, HeartRateStatus::JsonParseError);

    EXPECT_EQ(result.bpm, 0U);
    EXPECT_EQ(result.status, HeartRateStatus::JsonParseError);
}

TEST(
    SensorHeartRateSourceTest, StaysOnTheSensorWhenItRedirects
)
{
    const LocalHttpServer elsewhere(200, R"({"bpm": 90})");
    ASSERT_TRUE(elsewhere.isReady());
    const LocalHttpServer server(302, "", "Location: " + elsewhere.url() + "\r\n");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());

    const auto result = waitForHeartRate(source, HeartRateStatus::RequestFailed);

    EXPECT_EQ(result.bpm, 0U);
    EXPECT_EQ(result.status, HeartRateStatus::RequestFailed);
}

TEST(
    SensorHeartRateSourceTest, StaysSilentWhenTheSensorNeverWorked
)
{
    const LogRecorder log;
    const LocalHttpServer server(503, "");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());

    ASSERT_EQ(
        waitForHeartRate(source, HeartRateStatus::RequestFailed).status,
        HeartRateStatus::RequestFailed
    );
    std::this_thread::sleep_for(kSeveralPolls);

    EXPECT_EQ(log.count(), 0U);
}

TEST(
    SensorHeartRateSourceTest, LogsALostSensorOnce
)
{
    const LogRecorder log;
    std::optional<LocalHttpServer> server;
    server.emplace(200, R"({"bpm": 72})");
    ASSERT_TRUE(server->isReady());
    const std::string url = server->url();
    const SensorHeartRateSource source(url);
    ASSERT_EQ(waitForHeartRate(source, HeartRateStatus::Valid, 72).status, HeartRateStatus::Valid);

    server.reset();
    ASSERT_TRUE(log.waitFor(LogLevel::Warning, url + " failed: failed request"));
    std::this_thread::sleep_for(kSeveralPolls);

    EXPECT_EQ(log.count(), 1U);
}

TEST(
    SensorHeartRateSourceTest, LogsEachNewReasonAndTheRecoveryOnce
)
{
    const LogRecorder log;
    LocalHttpServer server(200, R"({"bpm": 72})");
    ASSERT_TRUE(server.isReady());
    const SensorHeartRateSource source(server.url());
    ASSERT_EQ(waitForHeartRate(source, HeartRateStatus::Valid, 72).status, HeartRateStatus::Valid);

    server.setResponse(200, R"({"bpm": )");
    ASSERT_TRUE(log.waitFor(LogLevel::Warning, "invalid JSON"));
    server.setResponse(200, R"({"bpm": 900})");
    ASSERT_TRUE(log.waitFor(LogLevel::Warning, "missing or out-of-range bpm"));
    server.setResponse(200, R"({"bpm": 76})");
    ASSERT_TRUE(log.waitFor(LogLevel::Info, "recovered"));
    std::this_thread::sleep_for(kSeveralPolls);

    EXPECT_EQ(log.count(), 3U);
}

#ifndef _WIN32
TEST(
    SensorHeartRateSourceTest, IgnoresTheProxyOfTheComputer
)
{
    const LocalHttpServer proxy(200, R"({"bpm": 90})");
    const LocalHttpServer server(200, R"({"bpm": 72})");
    ASSERT_TRUE(proxy.isReady());
    ASSERT_TRUE(server.isReady());
    const EnvironmentVariable variable("http_proxy", proxy.url());
    const SensorHeartRateSource source(server.url());

    EXPECT_EQ(waitForHeartRate(source, HeartRateStatus::Valid, 72).bpm, 72U);
}
#endif
