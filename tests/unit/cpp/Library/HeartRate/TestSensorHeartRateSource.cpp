#include "HeartRate/SensorHeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Library/HeartRate/TestSupport/HeartRateTestHelpers.hpp"
#include "Library/HeartRate/TestSupport/LocalHttpServer.hpp"
#ifndef _WIN32
#include "Library/TestSupport/EnvironmentVariable.hpp"
#endif

#include <gtest/gtest.h>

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
    SensorHeartRateSourceTest, IgnoresImpossibleHeartRates
)
{
    for (const auto* body : {R"({"bpm": 0})", R"({"bpm": -5})", R"({"bpm": 5000000000})"})
    {
        const LocalHttpServer server(200, body);
        ASSERT_TRUE(server.isReady());
        const SensorHeartRateSource source(server.url());
        ASSERT_TRUE(server.waitForRequests(2)) << body;

        EXPECT_EQ(source.read().status, HeartRateStatus::NoData) << body;
        EXPECT_EQ(source.read().bpm, 0U) << body;
    }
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
