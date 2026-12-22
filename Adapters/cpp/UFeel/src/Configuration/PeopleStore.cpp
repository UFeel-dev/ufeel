#include "ufeel/Configuration/PeopleStore.hpp"

#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp"
#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Native/Processor.hpp"

#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>

namespace ufeel
{

namespace
{

auto removeFolder(
    const std::filesystem::path& path
) -> bool
{
    std::error_code error;
    std::filesystem::remove_all(path, error);
    return !error;
}

} // namespace

PeopleStore::PeopleStore(
    const std::filesystem::path& path
)
    : path_(absoluteProfilePath(path))
{
}

auto PeopleStore::createDefault() -> PeopleStore
{
    return PeopleStore(userDataDirectory() / "UFeel" / fileName);
}

auto PeopleStore::path() const -> const std::filesystem::path&
{
    return path_;
}

auto PeopleStore::load(
    Processor& processor
) const -> ProfileLoadResult
{
    if (!hasProfileFiles(path_))
    {
        return ProfileLoadResult::Missing;
    }
    return processor.loadPeople(path_) ? ProfileLoadResult::Loaded : ProfileLoadResult::Invalid;
}

auto PeopleStore::save(
    Processor& processor
) const -> bool
{
    std::error_code error;
    std::filesystem::create_directories(path_.parent_path(), error);
    return !error && processor.savePeople(path_);
}

auto PeopleStore::eyeTrackingProfile(
    std::uint32_t personId
) const -> EyeTrackingCalibrationProfileStore
{
    return EyeTrackingCalibrationProfileStore(
        folderOf(personId) / EyeTrackingCalibrationProfileStore::fileName
    );
}

auto PeopleStore::emotionProfile(
    std::uint32_t personId
) const -> EmotionCalibrationProfileStore
{
    return EmotionCalibrationProfileStore(
        folderOf(personId) / EmotionCalibrationProfileStore::fileName
    );
}

auto PeopleStore::removeProfiles(
    std::uint32_t personId
) const -> bool
{
    return removeFolder(folderOf(personId));
}

auto PeopleStore::remove() const -> bool
{
    const bool removed = removeProfileFiles(path_);
    return removeFolder(rootFolder()) && removed;
}

auto PeopleStore::rootFolder() const -> std::filesystem::path
{
    return path_.parent_path() / "People";
}

auto PeopleStore::folderOf(
    std::uint32_t personId
) const -> std::filesystem::path
{
    if (personId == 0)
    {
        throw std::invalid_argument("A person id is required.");
    }
    return rootFolder() / std::to_string(personId);
}

} // namespace ufeel
