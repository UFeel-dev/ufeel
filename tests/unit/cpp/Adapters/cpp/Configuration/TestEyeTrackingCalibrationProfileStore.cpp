#include "Adapters/cpp/TestSupport/FakeProcessor.hpp"
#include "Adapters/cpp/TestSupport/TemporaryDirectory.hpp"
#include "ufeel/Configuration/EyeTrackingCalibrationProfileStore.hpp"
#include "ufeel/Configuration/ProfileStorage.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <optional>
#include <stdexcept>
#include <stdlib.h> // NOLINT(modernize-deprecated-headers): setenv, unsetenv and _putenv_s are not in <cstdlib>
#include <string>

namespace
{

#ifdef _WIN32
constexpr const char* kUserDataVariable = "LOCALAPPDATA";
#else
constexpr const char* kUserDataVariable = "XDG_DATA_HOME";
#endif

void setEnvironment(
    const char* name, const char* value
)
{
#ifdef _WIN32
    static_cast<void>(_putenv_s(name, value));
#else
    setenv(name, value, 1); // NOLINT(concurrency-mt-unsafe)
#endif
}

void unsetEnvironment(
    const char* name
)
{
#ifdef _WIN32
    static_cast<void>(_putenv_s(name, ""));
#else
    unsetenv(name); // NOLINT(concurrency-mt-unsafe)
#endif
}

class ScopedEnvironment
{
public:

    ScopedEnvironment(
        const char* name, const std::string& value
    )
        : name_(name)
        , previous_(read(name))
    {
        setEnvironment(name, value.c_str());
    }

    ScopedEnvironment(const ScopedEnvironment&) = delete;
    ScopedEnvironment(ScopedEnvironment&&) = delete;
    auto operator=(const ScopedEnvironment&) -> ScopedEnvironment& = delete;
    auto operator=(ScopedEnvironment&&) -> ScopedEnvironment& = delete;

    ~ScopedEnvironment()
    {
        if (previous_)
        {
            setEnvironment(name_, previous_->c_str());
        }
        else
        {
            unsetEnvironment(name_);
        }
    }

private:

    static auto read(
        const char* name
    ) -> std::optional<std::string>
    {
        const char* value = std::getenv(name); // NOLINT(concurrency-mt-unsafe)
        return value == nullptr ? std::nullopt : std::optional<std::string>(value);
    }

    const char* name_;
    std::optional<std::string> previous_;
};

} // namespace

TEST(
    EyeTrackingCalibrationProfileStoreTest, ReportsMissingProfiles
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::EyeTrackingCalibrationProfileStore profiles(directory.path() / "profile.txt");

    EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Missing);
}

TEST(
    EyeTrackingCalibrationProfileStoreTest, LoadsExistingProfiles
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::EyeTrackingCalibrationProfileStore profiles(directory.path() / "profile.txt");
    std::ofstream(profiles.path()) << "profile";

    EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Loaded);

    backend->eyeTrackingProfileLoaded = false;
    EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Invalid);
}

TEST(
    EyeTrackingCalibrationProfileStoreTest, CreatesTheDirectoryWhenSaving
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::EyeTrackingCalibrationProfileStore profiles(
        directory.path() / "a" / "b" / "profile.txt"
    );

    EXPECT_TRUE(profiles.save(processor));
    EXPECT_TRUE(std::filesystem::is_directory(directory.path() / "a" / "b"));

    backend->eyeTrackingProfileSaved = false;
    EXPECT_FALSE(profiles.save(processor));
}

TEST(
    EyeTrackingCalibrationProfileStoreTest, FailsToSaveWhenTheDirectoryCannotBeCreated
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    std::ofstream(directory.path() / "file") << "not a directory";
    const ufeel::EyeTrackingCalibrationProfileStore profiles(
        directory.path() / "file" / "profile.txt"
    );

    EXPECT_FALSE(profiles.save(processor));
}

TEST(
    EyeTrackingCalibrationProfileStoreTest, UsesAbsolutePaths
)
{
    const ufeel::EyeTrackingCalibrationProfileStore profiles("relative/../profile.txt");

    EXPECT_TRUE(profiles.path().is_absolute());
    EXPECT_EQ(profiles.path().filename(), "profile.txt");
    EXPECT_EQ(profiles.path().parent_path(), std::filesystem::current_path());
    EXPECT_THROW(ufeel::EyeTrackingCalibrationProfileStore(""), std::invalid_argument);
}

TEST(
    EyeTrackingCalibrationProfileStoreTest, StoresTheDefaultProfileInTheUserDataDirectory
)
{
    const TemporaryDirectory directory;
    const ScopedEnvironment dataHome(kUserDataVariable, directory.path().string());

    EXPECT_EQ(
        ufeel::EyeTrackingCalibrationProfileStore::createDefault().path(),
        directory.path() / "UFeel" / "eyeTracking-profile-v4.txt"
    );
}

#ifndef _WIN32
TEST(
    EyeTrackingCalibrationProfileStoreTest, FallsBackToTheHomeDirectory
)
{
    const TemporaryDirectory directory;
    const ScopedEnvironment dataHome("XDG_DATA_HOME", "relative");
    const ScopedEnvironment home("HOME", directory.path().string());

    EXPECT_EQ(
        ufeel::EyeTrackingCalibrationProfileStore::createDefault().path(),
        directory.path() / ".local" / "share" / "UFeel" / "eyeTracking-profile-v4.txt"
    );
}
#endif

TEST(
    EyeTrackingCalibrationProfileStoreTest, LoadsTheLeftoversOfAnInterruptedSave
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::EyeTrackingCalibrationProfileStore profiles(directory.path() / "profile.txt");

    for (const char* suffix : {".tmp", ".bak"})
    {
        const auto leftover = profiles.path().string() + suffix;
        std::ofstream(leftover) << "profile";
        EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Loaded) << suffix;
        std::filesystem::remove(leftover);
    }
}
