#include "ufeel/Configuration/ProfileStorage.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <system_error>

#ifdef _WIN32
#include <cstddef>
#include <memory>
#endif

namespace ufeel
{

namespace
{

constexpr std::array<const char*, 3> profileFileSuffixes{"", ".tmp", ".bak"};

auto profileFile(
    const std::filesystem::path& path, const char* suffix
) -> std::filesystem::path
{
    auto file = path;
    file += suffix;
    return file;
}

#ifdef _WIN32
auto environmentPath(
    const wchar_t* name
) -> std::optional<std::filesystem::path>
{
    wchar_t* value = nullptr;
    std::size_t length = 0;
    if (_wdupenv_s(&value, &length, name) != 0 || value == nullptr)
    {
        return std::nullopt;
    }
    const std::unique_ptr<wchar_t, decltype(&std::free)> owned(value, &std::free);
    if (*value == L'\0')
    {
        return std::nullopt;
    }
    return std::filesystem::path(value);
}
#else
auto environmentPath(
    const char* name
) -> std::optional<std::filesystem::path>
{
    // NOLINTNEXTLINE(concurrency-mt-unsafe): UFeel never writes the environment.
    const char* value = std::getenv(name);
    if (value == nullptr || *value == '\0')
    {
        return std::nullopt;
    }
    return std::filesystem::path(value);
}
#endif

} // namespace

auto userDataDirectory() -> std::filesystem::path
{
#ifdef _WIN32
    if (auto localAppData = environmentPath(L"LOCALAPPDATA"))
    {
        return *localAppData;
    }
#else
#ifdef __APPLE__
    if (auto home = environmentPath("HOME"))
    {
        return *home / "Library" / "Application Support";
    }
#else
    if (auto dataHome = environmentPath("XDG_DATA_HOME"); dataHome && dataHome->is_absolute())
    {
        return *dataHome;
    }
    if (auto home = environmentPath("HOME"))
    {
        return *home / ".local" / "share";
    }
#endif
#endif

    throw std::runtime_error("Cannot determine the per-user application data directory.");
}

auto absoluteProfilePath(
    const std::filesystem::path& path
) -> std::filesystem::path
{
    if (path.empty())
    {
        throw std::invalid_argument("A profile path is required.");
    }
    return std::filesystem::absolute(path).lexically_normal();
}

auto hasProfileFiles(
    const std::filesystem::path& path
) -> bool
{
    return std::ranges::any_of(profileFileSuffixes, [&path](const char* suffix) -> bool {
        std::error_code error;
        return std::filesystem::is_regular_file(profileFile(path, suffix), error);
    });
}

auto removeProfileFiles(
    const std::filesystem::path& path
) -> bool
{
    bool removed = true;
    for (const char* suffix : profileFileSuffixes)
    {
        std::error_code error;
        std::filesystem::remove(profileFile(path, suffix), error);
        removed = removed && !error;
    }
    return removed;
}

} // namespace ufeel
