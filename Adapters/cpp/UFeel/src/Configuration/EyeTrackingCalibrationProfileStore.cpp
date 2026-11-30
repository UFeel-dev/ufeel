#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp"

#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Native/Processor.hpp"

#include <filesystem>
#include <system_error>

namespace ufeel
{

EyeTrackingCalibrationProfileStore::EyeTrackingCalibrationProfileStore(
    const std::filesystem::path& path
)
    : path_(absoluteProfilePath(path))
{
}

auto EyeTrackingCalibrationProfileStore::createDefault() -> EyeTrackingCalibrationProfileStore
{
    return EyeTrackingCalibrationProfileStore(userDataDirectory() / "UFeel" / fileName);
}

auto EyeTrackingCalibrationProfileStore::path() const -> const std::filesystem::path&
{
    return path_;
}

auto EyeTrackingCalibrationProfileStore::load(
    Processor& processor
) const -> ProfileLoadResult
{
    if (!hasProfileFiles(path_))
    {
        return ProfileLoadResult::Missing;
    }

    return processor.loadEyeTrackingCalibrationProfile(path_) ? ProfileLoadResult::Loaded
                                                              : ProfileLoadResult::Invalid;
}

auto EyeTrackingCalibrationProfileStore::save(
    Processor& processor
) const -> bool
{
    std::error_code error;
    std::filesystem::create_directories(path_.parent_path(), error);
    return !error && processor.saveEyeTrackingCalibrationProfile(path_);
}

} // namespace ufeel
