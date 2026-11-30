#ifndef UTILS_PROFILEFILE_HPP
#define UTILS_PROFILEFILE_HPP

#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <ios>
#include <istream>
#include <ostream>
#include <system_error>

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
    const std::filesystem::path& path, const std::function<void(std::ostream&)>& write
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
        if (input && read(input))
        {
            return true;
        }
    }
    return false;
}

#endif // UTILS_PROFILEFILE_HPP
