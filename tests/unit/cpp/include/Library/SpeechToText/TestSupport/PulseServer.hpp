#ifndef LIBRARY_SPEECHTOTEXT_TESTSUPPORT_PULSESERVER_HPP
#define LIBRARY_SPEECHTOTEXT_TESTSUPPORT_PULSESERVER_HPP

#include "Library/TestSupport/ChildProcess.hpp"
#include "Library/TestSupport/EnvironmentVariable.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class PulseServer
{
public:

    PulseServer()
    {
        if (start())
        {
            address_.emplace("PULSE_SERVER", "unix:" + (directory_.path() / "native").string());
            ready_ = pactl({"info"});
        }
    }

    void stop()
    {
        server_.reset();
        std::filesystem::remove(directory_.path() / "native");
    }

    auto start() -> bool
    {
        const auto server = findProgram("pulseaudio");
        if (server.empty() || directory_.path().empty())
        {
            return false;
        }

        const auto socket = directory_.path() / "native";
        const auto script = directory_.path() / "default.pa";
        std::ofstream(script) << "load-module module-native-protocol-unix auth-anonymous=1 socket="
                              << socket.string()
                              << "\nload-module module-null-sink sink_name=out"
                                 "\nload-module module-null-source source_name=mic\n";
        const auto home = directory_.path().string();
        server_ = std::make_unique<ChildProcess>(
            std::vector<std::string>{
                server.string(),
                "-n",
                "--daemonize=no",
                "--exit-idle-time=-1",
                "--disable-shm=yes",
                "--use-pid-file=no",
                "--file=" + script.string(),
            },
            std::map<std::string, std::string>{
                {"HOME", home},
                {"XDG_CONFIG_HOME", home},
                {"XDG_RUNTIME_DIR", home},
            }
        );
        return server_->started() &&
               waitUntil([&socket] -> bool { return std::filesystem::exists(socket); });
    }

    [[nodiscard]] auto ready() const -> bool
    {
        return ready_;
    }

    [[nodiscard]] static auto pactl(
        std::vector<std::string> arguments
    ) -> bool
    {
        arguments.insert(arguments.begin(), "pactl");
        return runProgram(arguments) == 0;
    }

private:

    SocketDirectory directory_;
    std::unique_ptr<ChildProcess> server_;
    std::optional<EnvironmentVariable> address_;
    bool ready_ = false;
};

#endif // LIBRARY_SPEECHTOTEXT_TESTSUPPORT_PULSESERVER_HPP
