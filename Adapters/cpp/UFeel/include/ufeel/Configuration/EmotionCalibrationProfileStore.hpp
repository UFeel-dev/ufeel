#ifndef UFEEL_CONFIGURATION_EMOTIONCALIBRATIONPROFILESTORE_HPP
#define UFEEL_CONFIGURATION_EMOTIONCALIBRATIONPROFILESTORE_HPP

#include "ufeel/Configuration/ProfileStorage.hpp"
#include "ufeel/Native/Processor.hpp"

#include <filesystem>
#include <string_view>

namespace ufeel
{

class EmotionCalibrationProfileStore
{
public:

    static constexpr std::string_view fileName = "emotion-profile-v1.txt";

    explicit EmotionCalibrationProfileStore(const std::filesystem::path& path);

    [[nodiscard]] static auto createDefault() -> EmotionCalibrationProfileStore;

    [[nodiscard]] auto path() const -> const std::filesystem::path&;

    [[nodiscard]] auto load(Processor& processor) const -> ProfileLoadResult;
    [[nodiscard]] auto save(Processor& processor) const -> bool;
    [[nodiscard]] auto remove() const -> bool;

private:

    std::filesystem::path path_;
};

} // namespace ufeel

#endif // UFEEL_CONFIGURATION_EMOTIONCALIBRATIONPROFILESTORE_HPP
