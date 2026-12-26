#ifndef LIBRARY_TESTSUPPORT_PRIVATEDBUSBUS_HPP
#define LIBRARY_TESTSUPPORT_PRIVATEDBUSBUS_HPP

#include "Library/TestSupport/ChildProcess.hpp"
#include "Library/TestSupport/EnvironmentVariable.hpp"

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
        : variable_("DBUS_SYSTEM_BUS_ADDRESS", address)
    {
    }

    SystemBusAddress(const SystemBusAddress&) = delete;
    SystemBusAddress(SystemBusAddress&&) = delete;
    auto operator=(const SystemBusAddress&) -> SystemBusAddress& = delete;
    auto operator=(SystemBusAddress&&) -> SystemBusAddress& = delete;

    ~SystemBusAddress()
    {
        dbus_shutdown();
    }

private:

    EnvironmentVariable variable_;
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
        if (!start())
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

    void stop()
    {
        daemon_.reset();
        std::filesystem::remove(directory_.path() / "bus");
    }

    auto start() -> bool
    {
        const auto socket = directory_.path() / "bus";
        daemon_ = std::make_unique<ChildProcess>(std::vector<std::string>{
            findProgram("dbus-daemon").string(),
            "--nofork",
            "--nopidfile",
            "--config-file=" + (directory_.path() / "bus.conf").string(),
        });
        return daemon_->started() &&
               waitUntil([&socket] -> bool { return std::filesystem::exists(socket); });
    }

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
