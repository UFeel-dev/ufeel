#include <cstdlib>
#include <gtest/gtest.h>

namespace
{

class NoSystemServices final : public ::testing::Environment
{
public:

    void SetUp() override
    {
        ::setenv("DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/nonexistent/ufeel-test-system-bus", 1);
        ::setenv("PULSE_SERVER", "unix:/nonexistent/ufeel-test-pulse", 1);
    }
};

[[maybe_unused]] auto* const environment =
    ::testing::AddGlobalTestEnvironment(new NoSystemServices);

} // namespace
