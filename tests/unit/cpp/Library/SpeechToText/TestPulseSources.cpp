#include "Library/SpeechToText/TestSupport/PulseServer.hpp"
#include "Library/TestSupport/ChildProcess.hpp"
#include "Library/TestSupport/EnvironmentVariable.hpp"
#include "SpeechToText/PulseSources.hpp"

#include <algorithm>
#include <chrono>
#include <gtest/gtest.h>
#include <optional>
#include <string>
#include <thread>

namespace
{

auto findSource(
    const PulseSources& sources, const std::string& name
) -> std::optional<PulseSource>
{
    const auto found = std::ranges::find(sources.sources, name, &PulseSource::name);
    return found != sources.sources.end() ? std::optional(*found) : std::nullopt;
}

class PulseSourcesTest : public ::testing::Test
{
protected:

    void SetUp() override
    {
        if (findProgram("pulseaudio").empty())
        {
            GTEST_SKIP() << "pulseaudio is not installed";
        }
        ASSERT_TRUE(server_.ready());
    }

    PulseServer server_;
};

class PulseSourcesWithoutServerTest : public ::testing::Test
{
protected:

    SocketDirectory directory_;
    EnvironmentVariable pulseServer_{"PULSE_SERVER", (directory_.path() / "missing").string()};
};

} // namespace

TEST_F(
    PulseSourcesTest, ListsTheSourcesAndTheDefault
)
{
    const auto sources = readPulseSources();

    ASSERT_TRUE(sources.has_value());
    EXPECT_EQ(sources.value().defaultSource, "mic");
    const auto microphone = findSource(sources.value(), "mic");
    ASSERT_TRUE(microphone.has_value());
    EXPECT_FALSE(microphone.value().isMonitor);
    EXPECT_FALSE(microphone.value().description.empty());
    const auto monitor = findSource(sources.value(), "out.monitor");
    ASSERT_TRUE(monitor.has_value());
    EXPECT_TRUE(monitor.value().isMonitor);
}

TEST_F(
    PulseSourcesTest, ReportsAnAddedSourceOnce
)
{
    PulseSourceMonitor monitor;
    int added = 0;

    ASSERT_TRUE(waitUntil([&monitor, &added] -> bool {
        static_cast<void>(PulseServer::pactl(
            {"load-module", "module-null-source", "source_name=added" + std::to_string(added++)}
        ));
        return monitor.takeChanged();
    }));
    EXPECT_FALSE(monitor.takeChanged());
}

TEST_F(
    PulseSourcesTest, ReportsADefaultSourceChangeButNotAVolumeChange
)
{
    const auto changed = watchPulseSources();
    ASSERT_TRUE(waitUntil([&changed] -> bool {
        static_cast<void>(
            PulseServer::pactl({"load-module", "module-null-source", "source_name=second"})
        );
        return changed();
    }));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    static_cast<void>(changed());

    ASSERT_TRUE(PulseServer::pactl({"set-source-volume", "mic", "50%"}));
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_FALSE(changed());

    ASSERT_TRUE(PulseServer::pactl({"set-default-source", "second"}));
    EXPECT_TRUE(waitUntil(changed));
}

TEST_F(
    PulseSourcesWithoutServerTest, FindsNoSources
)
{
    EXPECT_FALSE(readPulseSources().has_value());
}

TEST_F(
    PulseSourcesWithoutServerTest, NeverReportsAChange
)
{
    PulseSourceMonitor monitor;

    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT_FALSE(monitor.takeChanged());
}

TEST_F(
    PulseSourcesTest, ReportsAChangeWhenTheServerComesBack
)
{
    PulseSourceMonitor monitor;
    ASSERT_TRUE(waitUntil([&monitor] -> bool {
        static_cast<void>(
            PulseServer::pactl({"load-module", "module-null-source", "source_name=added"})
        );
        return monitor.takeChanged();
    }));

    server_.stop();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    static_cast<void>(monitor.takeChanged());
    ASSERT_TRUE(server_.start());

    EXPECT_TRUE(waitUntil([&monitor] -> bool { return monitor.takeChanged(); }));
}
