#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"

#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Native/Processor.hpp"

#include <filesystem>
#include <system_error>

namespace ufeel
{

EmotionCalibrationProfileStore::EmotionCalibrationProfileStore(
    const std::filesystem::path& path
)
    : path_(absoluteProfilePath(path))
{
}

auto EmotionCalibrationProfileStore::createDefault() -> EmotionCalibrationProfileStore
{
    return EmotionCalibrationProfileStore(userDataDirectory() / "UFeel" / fileName);
}

auto EmotionCalibrationProfileStore::path() const -> const std::filesystem::path&
{
    return path_;
}

auto EmotionCalibrationProfileStore::load(
    Processor& processor
) const -> ProfileLoadResult
{
    if (!hasProfileFiles(path_))
    {
        return ProfileLoadResult::Missing;
    }

    return processor.loadEmotionCalibrationProfile(path_) ? ProfileLoadResult::Loaded
                                                          : ProfileLoadResult::Invalid;
}

auto EmotionCalibrationProfileStore::save(
    Processor& processor
) const -> bool
{
    std::error_code error;
    std::filesystem::create_directories(path_.parent_path(), error);
    return !error && processor.saveEmotionCalibrationProfile(path_);
}

auto EmotionCalibrationProfileStore::remove() const -> bool
{
    return removeProfileFiles(path_);
}

} // namespace ufeel
