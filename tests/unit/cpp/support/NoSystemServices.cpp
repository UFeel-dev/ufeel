#include "Library/TestSupport/EnvironmentVariable.hpp"

#include <gtest/gtest.h>
#include <optional>

namespace
{

class NoSystemServices final : public ::testing::Environment
{
public:

    void SetUp() override
    {
        systemBus_.emplace(
            "DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/nonexistent/ufeel-test-system-bus"
        );
        pulseServer_.emplace("PULSE_SERVER", "unix:/nonexistent/ufeel-test-pulse");
    }

    void TearDown() override
    {
        pulseServer_.reset();
        systemBus_.reset();
    }

private:

    std::optional<EnvironmentVariable> systemBus_;
    std::optional<EnvironmentVariable> pulseServer_;
};

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): gtest registers environments before main
const ::testing::Environment* const environment =
    ::testing::AddGlobalTestEnvironment(new NoSystemServices);

} // namespace
