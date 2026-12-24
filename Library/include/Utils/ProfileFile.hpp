#ifndef UTILS_PROFILEFILE_HPP
#define UTILS_PROFILEFILE_HPP

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <ios>
#include <istream>
#include <locale>
#include <ostream>
#include <system_error>

enum class ProfileAccess : std::uint8_t
{
    Default,
    OwnerOnly,
};

inline auto profileTemporaryPath(
    const std::filesystem::path& path
) -> std::filesystem::path
{
    auto temporaryPath = path;
    temporaryPath += ".tmp";
    return temporaryPath;
}

inline auto profileBackupPath(
    const std::filesystem::path& path
) -> std::filesystem::path
{
    auto backupPath = path;
    backupPath += ".bak";
    return backupPath;
}

inline auto writeProfileFile(
    const std::filesystem::path& path,
    const std::function<void(std::ostream&)>& write,
    ProfileAccess access = ProfileAccess::Default
) -> bool
{
    const auto temporaryPath = profileTemporaryPath(path);
    const auto backupPath = profileBackupPath(path);
    const auto discardTemporary = [&temporaryPath]() -> bool {
        std::error_code ignored;
        std::filesystem::remove(temporaryPath, ignored);
        return false;
    };

    std::error_code error;
    const auto existing = std::filesystem::status(path, error);
    if (std::filesystem::exists(existing) && !std::filesystem::is_regular_file(existing))
    {
        return false;
    }

    std::filesystem::remove(temporaryPath, error);
    if (error)
    {
        return false;
    }

    {
        std::ofstream output(temporaryPath, std::ios::trunc);
        if (!output)
        {
            return false;
        }

        if (access == ProfileAccess::OwnerOnly)
        {
            std::filesystem::permissions(
                temporaryPath,
                std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                error
            );
            if (error)
            {
                output.close();
                return discardTemporary();
            }
        }

        output.imbue(std::locale::classic());
        write(output);
        output.flush();
        if (!output)
        {
            output.close();
            return discardTemporary();
        }
    }

    const bool hasExistingProfile = std::filesystem::exists(path, error);
    if (error)
    {
        return discardTemporary();
    }

    if (hasExistingProfile)
    {
        std::filesystem::remove(backupPath, error);
        if (error)
        {
            return discardTemporary();
        }

        std::filesystem::rename(path, backupPath, error);
        if (error)
        {
            return discardTemporary();
        }
    }

    std::filesystem::rename(temporaryPath, path, error);
    if (error)
    {
        if (hasExistingProfile)
        {
            std::error_code restoreError;
            std::filesystem::rename(backupPath, path, restoreError);
        }
        return discardTemporary();
    }

    std::filesystem::remove(backupPath, error);
    return true;
}

inline auto readProfileFile(
    const std::filesystem::path& path, const std::function<bool(std::istream&)>& read
) -> bool
{
    for (const auto& candidate : {path, profileTemporaryPath(path), profileBackupPath(path)})
    {
        std::ifstream input(candidate);
        input.imbue(std::locale::classic());
        if (input && read(input))
        {
            return true;
        }
    }
    return false;
}

#endif // UTILS_PROFILEFILE_HPP
