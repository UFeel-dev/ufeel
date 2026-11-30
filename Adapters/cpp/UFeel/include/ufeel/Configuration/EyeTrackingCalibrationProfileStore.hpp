#ifndef UFEEL_CONFIGURATION_EYETRACKINGCALIBRATIONPROFILESTORE_HPP
#define UFEEL_CONFIGURATION_EYETRACKINGCALIBRATIONPROFILESTORE_HPP

#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Native/Processor.hpp"

#include <filesystem>
#include <string_view>

namespace ufeel
{

class EyeTrackingCalibrationProfileStore
{
public:

    static constexpr std::string_view fileName = "eyeTracking-profile-v4.txt";

    explicit EyeTrackingCalibrationProfileStore(const std::filesystem::path& path);

    [[nodiscard]] static auto createDefault() -> EyeTrackingCalibrationProfileStore;

    [[nodiscard]] auto path() const -> const std::filesystem::path&;

    [[nodiscard]] auto load(Processor& processor) const -> ProfileLoadResult;
    [[nodiscard]] auto save(Processor& processor) const -> bool;

private:

    std::filesystem::path path_;
};

} // namespace ufeel

#endif // UFEEL_CONFIGURATION_EYETRACKINGCALIBRATIONPROFILESTORE_HPP
