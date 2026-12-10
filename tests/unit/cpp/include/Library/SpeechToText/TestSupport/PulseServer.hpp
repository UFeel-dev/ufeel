#ifndef LIBRARY_SPEECHTOTEXT_TESTSUPPORT_PULSESERVER_HPP
#define LIBRARY_SPEECHTOTEXT_TESTSUPPORT_PULSESERVER_HPP

#include "Library/TestSupport/ChildProcess.hpp"

#include <cstdlib>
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
        const auto server = findProgram("pulseaudio");
        if (server.empty() || directory_.path().empty())
        {
            return;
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
        if (!server_->started() ||
            !waitUntil([&socket] -> bool { return std::filesystem::exists(socket); }))
        {
            return;
        }

        address_ = "unix:" + socket.string();
        if (const char* previous = std::getenv("PULSE_SERVER"))
        {
            previous_ = previous;
        }
        ::setenv("PULSE_SERVER", address_.c_str(), 1);
        ready_ = pactl({"info"});
    }

    PulseServer(const PulseServer&) = delete;
    PulseServer(PulseServer&&) = delete;
    auto operator=(const PulseServer&) -> PulseServer& = delete;
    auto operator=(PulseServer&&) -> PulseServer& = delete;

    ~PulseServer()
    {
        if (previous_)
        {
            ::setenv("PULSE_SERVER", previous_->c_str(), 1);
        }
        else if (!address_.empty())
        {
            ::unsetenv("PULSE_SERVER");
        }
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
    std::string address_;
    std::optional<std::string> previous_;
    bool ready_ = false;
};

#endif // LIBRARY_SPEECHTOTEXT_TESTSUPPORT_PULSESERVER_HPP
