#ifndef UFEEL_CONFIGURATION_PROFILESTORAGE_HPP
#define UFEEL_CONFIGURATION_PROFILESTORAGE_HPP

#include <cstdint>
#include <filesystem>

namespace ufeel
{

enum class ProfileLoadResult : std::uint8_t
{
    Missing,
    Loaded,
    Invalid,
};

[[nodiscard]] auto userDataDirectory() -> std::filesystem::path;

[[nodiscard]] auto absoluteProfilePath(const std::filesystem::path& path) -> std::filesystem::path;

[[nodiscard]] auto hasProfileFiles(const std::filesystem::path& path) -> bool;

[[nodiscard]] auto removeProfileFiles(const std::filesystem::path& path) -> bool;

} // namespace ufeel

#endif // UFEEL_CONFIGURATION_PROFILESTORAGE_HPP
