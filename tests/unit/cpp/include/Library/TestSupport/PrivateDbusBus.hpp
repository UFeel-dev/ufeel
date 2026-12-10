#ifndef LIBRARY_TESTSUPPORT_PRIVATEDBUSBUS_HPP
#define LIBRARY_TESTSUPPORT_PRIVATEDBUSBUS_HPP

#include "Library/TestSupport/ChildProcess.hpp"

#include <cstdlib>
#include <dbus/dbus.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>

// ! close every connection before the scope ends, libdbus caches the address per process
// and it is reset then.
class SystemBusAddress
{
public:

    explicit SystemBusAddress(
        const std::string& address
    )
    {
        if (const char* previous = std::getenv(kVariable))
        {
            previous_ = previous;
        }
        ::setenv(kVariable, address.c_str(), 1);
    }

    SystemBusAddress(const SystemBusAddress&) = delete;
    SystemBusAddress(SystemBusAddress&&) = delete;
    auto operator=(const SystemBusAddress&) -> SystemBusAddress& = delete;
    auto operator=(SystemBusAddress&&) -> SystemBusAddress& = delete;

    ~SystemBusAddress()
    {
        dbus_shutdown();
        if (previous_)
        {
            ::setenv(kVariable, previous_->c_str(), 1);
        }
        else
        {
            ::unsetenv(kVariable);
        }
    }

private:

    static constexpr const char* kVariable = "DBUS_SYSTEM_BUS_ADDRESS";

    std::optional<std::string> previous_;
};

class PrivateDbusBus
{
public:

    PrivateDbusBus()
    {
        const auto daemon = findProgram("dbus-daemon");
        if (daemon.empty() || directory_.path().empty())
        {
            return;
        }

        const auto socket = directory_.path() / "bus";
        const auto configuration = directory_.path() / "bus.conf";
        std::ofstream(configuration)
            << "<busconfig><type>system</type><listen>unix:path=" << socket.string()
            << "</listen><auth>EXTERNAL</auth><policy context=\"default\">"
               "<allow user=\"*\"/><allow own=\"*\"/><allow send_destination=\"*\"/>"
               "<allow receive_sender=\"*\"/></policy></busconfig>";
        daemon_ = std::make_unique<ChildProcess>(std::vector<std::string>{
            daemon.string(), "--nofork", "--nopidfile", "--config-file=" + configuration.string()});
        if (!daemon_->started() ||
            !waitUntil([&socket] -> bool { return std::filesystem::exists(socket); }))
        {
            return;
        }

        address_ = "unix:path=" + socket.string();
        systemBus_ = std::make_unique<SystemBusAddress>(address_);
    }

    PrivateDbusBus(const PrivateDbusBus&) = delete;
    PrivateDbusBus(PrivateDbusBus&&) = delete;
    auto operator=(const PrivateDbusBus&) -> PrivateDbusBus& = delete;
    auto operator=(PrivateDbusBus&&) -> PrivateDbusBus& = delete;
    ~PrivateDbusBus() = default;

    [[nodiscard]] auto address() const -> const std::string&
    {
        return address_;
    }

private:

    SocketDirectory directory_;
    std::unique_ptr<ChildProcess> daemon_;
    std::string address_;
    std::unique_ptr<SystemBusAddress> systemBus_;
};

#endif // LIBRARY_TESTSUPPORT_PRIVATEDBUSBUS_HPP
