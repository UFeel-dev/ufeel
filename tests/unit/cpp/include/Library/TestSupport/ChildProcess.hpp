#ifndef LIBRARY_TESTSUPPORT_CHILDPROCESS_HPP
#define LIBRARY_TESTSUPPORT_CHILDPROCESS_HPP

#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <functional>
#include <map>
#include <spawn.h>
#include <string>
#include <string_view>
#include <sys/types.h>
#include <sys/wait.h>
#include <system_error>
#include <thread>
#include <unistd.h>
#include <vector>

extern char** environ; // NOLINT(readability-redundant-declaration)

inline auto findProgram(
    std::string_view name
) -> std::filesystem::path
{
    const char* path = std::getenv("PATH");
    std::string_view directories = path != nullptr ? path : "";
    while (!directories.empty())
    {
        const auto separator = directories.find(':');
        const std::filesystem::path candidate =
            std::filesystem::path(directories.substr(0, separator)) / name;
        if (::access(candidate.c_str(), X_OK) == 0)
        {
            return candidate;
        }
        directories = separator == std::string_view::npos ? std::string_view{}
                                                          : directories.substr(separator + 1);
    }
    return {};
}

inline auto waitUntil(
    const std::function<bool()>& condition,
    std::chrono::milliseconds timeout = std::chrono::seconds(5)
) -> bool
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!condition())
    {
        if (std::chrono::steady_clock::now() > deadline)
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return true;
}

class ChildProcess
{
public:

    explicit ChildProcess(
        const std::vector<std::string>& arguments,
        const std::map<std::string, std::string>& environment = {}
    )
    {
        std::vector<char*> argv;
        argv.reserve(arguments.size() + 1);
        for (const auto& argument : arguments)
        {
            argv.push_back(const_cast<char*>(argument.c_str()));
        }
        argv.push_back(nullptr);

        std::vector<std::string> variables;
        for (char** variable = environ; *variable != nullptr; ++variable)
        {
            const std::string_view entry(*variable);
            if (!environment.contains(std::string(entry.substr(0, entry.find('=')))))
            {
                variables.emplace_back(entry);
            }
        }
        for (const auto& [name, value] : environment)
        {
            variables.push_back(name + "=" + value);
        }
        std::vector<char*> envp;
        envp.reserve(variables.size() + 1);
        for (auto& variable : variables)
        {
            envp.push_back(variable.data());
        }
        envp.push_back(nullptr);

        posix_spawn_file_actions_t actions{};
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
        if (::posix_spawn(&pid_, argv.front(), &actions, nullptr, argv.data(), envp.data()) != 0)
        {
            pid_ = -1;
        }
        posix_spawn_file_actions_destroy(&actions);
    }

    ChildProcess(const ChildProcess&) = delete;
    ChildProcess(ChildProcess&&) = delete;
    auto operator=(const ChildProcess&) -> ChildProcess& = delete;
    auto operator=(ChildProcess&&) -> ChildProcess& = delete;

    ~ChildProcess()
    {
        if (pid_ > 0)
        {
            ::kill(pid_, SIGTERM);
            ::waitpid(pid_, nullptr, 0);
        }
    }

    [[nodiscard]] auto started() const -> bool
    {
        return pid_ > 0;
    }

private:

    pid_t pid_ = -1;
};

inline auto runProgram(
    const std::vector<std::string>& arguments
) -> int
{
    std::vector<char*> argv;
    argv.reserve(arguments.size() + 1);
    for (const auto& argument : arguments)
    {
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions{};
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t pid = -1;
    const int spawned = ::posix_spawnp(&pid, argv.front(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    int status = 0;
    if (spawned != 0 || ::waitpid(pid, &status, 0) != pid || !WIFEXITED(status))
    {
        return -1;
    }
    return WEXITSTATUS(status);
}

class SocketDirectory
{
public:

    SocketDirectory()
    {
        std::string pattern = (std::filesystem::temp_directory_path() / "ufeel-XXXXXX").string();
        if (::mkdtemp(pattern.data()) != nullptr)
        {
            path_ = pattern;
        }
    }

    SocketDirectory(const SocketDirectory&) = delete;
    SocketDirectory(SocketDirectory&&) = delete;
    auto operator=(const SocketDirectory&) -> SocketDirectory& = delete;
    auto operator=(SocketDirectory&&) -> SocketDirectory& = delete;

    ~SocketDirectory()
    {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    [[nodiscard]] auto path() const -> const std::filesystem::path&
    {
        return path_;
    }

private:

    std::filesystem::path path_;
};

#endif // LIBRARY_TESTSUPPORT_CHILDPROCESS_HPP
