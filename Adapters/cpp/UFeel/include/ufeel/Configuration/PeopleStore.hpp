#ifndef UFEEL_CONFIGURATION_PEOPLESTORE_HPP
#define UFEEL_CONFIGURATION_PEOPLESTORE_HPP

#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp"
#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Native/Processor.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace ufeel
{

/** The remembered faces, and one folder per person for their name and calibrations. */
class PeopleStore
{
public:

    static constexpr std::string_view fileName = "people-v1.txt";

    explicit PeopleStore(const std::filesystem::path& path);

    [[nodiscard]] static auto createDefault() -> PeopleStore;

    [[nodiscard]] auto path() const -> const std::filesystem::path&;

    [[nodiscard]] auto load(Processor& processor) const -> ProfileLoadResult;
    [[nodiscard]] auto save(Processor& processor) const -> bool;

    [[nodiscard]] auto eyeTrackingProfile(std::uint32_t personId) const
        -> EyeTrackingCalibrationProfileStore;
    [[nodiscard]] auto emotionProfile(std::uint32_t personId) const
        -> EmotionCalibrationProfileStore;

    /** Empty without a name. */
    [[nodiscard]] auto name(std::uint32_t personId) const -> std::string;
    /** An empty name removes it. False when the file could not be changed. */
    [[nodiscard]] auto setName(std::uint32_t personId, std::string_view name) const -> bool;

    /** Removes the name and calibrations of this person, not their face. */
    [[nodiscard]] auto removeProfiles(std::uint32_t personId) const -> bool;
    /** Removes every face, name and calibration. */
    [[nodiscard]] auto remove() const -> bool;

private:

    [[nodiscard]] auto rootFolder() const -> std::filesystem::path;
    [[nodiscard]] auto folderOf(std::uint32_t personId) const -> std::filesystem::path;

    std::filesystem::path path_;
};

} // namespace ufeel

#endif // UFEEL_CONFIGURATION_PEOPLESTORE_HPP
