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
#include <stdlib.h> // NOLINT(modernize-deprecated-headers): setenv, unsetenv and _wputenv_s are not in <cstdlib>

#ifdef _WIN32
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#endif

namespace
{

#ifdef _WIN32
constexpr const char* kUserDataVariable = "LOCALAPPDATA";
#else
constexpr const char* kUserDataVariable = "XDG_DATA_HOME";
#endif

class ScopedEnvironment
{
public:

    ScopedEnvironment(
        const char* name, const std::filesystem::path& value
    )
        : name_(name)
        , previous_(read(name))
    {
        write(name, value);
    }

    ScopedEnvironment(const ScopedEnvironment&) = delete;
    ScopedEnvironment(ScopedEnvironment&&) = delete;
    auto operator=(const ScopedEnvironment&) -> ScopedEnvironment& = delete;
    auto operator=(ScopedEnvironment&&) -> ScopedEnvironment& = delete;

    ~ScopedEnvironment()
    {
        if (previous_)
        {
            write(name_, *previous_);
        }
        else
        {
            erase(name_);
        }
    }

private:

#ifdef _WIN32
    static auto wide(
        const char* name
    ) -> std::wstring
    {
        return {name, name + std::strlen(name)};
    }

    static auto read(
        const char* name
    ) -> std::optional<std::filesystem::path>
    {
        wchar_t* value = nullptr;
        std::size_t length = 0;
        if (_wdupenv_s(&value, &length, wide(name).c_str()) != 0 || value == nullptr)
        {
            return std::nullopt;
        }
        const std::unique_ptr<wchar_t, decltype(&std::free)> owned(value, &std::free);
        return std::filesystem::path(value);
    }

    static void write(
        const char* name, const std::filesystem::path& value
    )
    {
        static_cast<void>(_wputenv_s(wide(name).c_str(), value.c_str()));
    }

    static void erase(
        const char* name
    )
    {
        static_cast<void>(_wputenv_s(wide(name).c_str(), L""));
    }
#else
    static auto read(
        const char* name
    ) -> std::optional<std::filesystem::path>
    {
        const char* value = std::getenv(name); // NOLINT(concurrency-mt-unsafe)
        return value == nullptr ? std::nullopt : std::optional<std::filesystem::path>(value);
    }

    static void write(
        const char* name, const std::filesystem::path& value
    )
    {
        setenv(name, value.c_str(), 1); // NOLINT(concurrency-mt-unsafe)
    }

    static void erase(
        const char* name
    )
    {
        unsetenv(name); // NOLINT(concurrency-mt-unsafe)
    }
#endif

    const char* name_;
    std::optional<std::filesystem::path> previous_;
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
    const ScopedEnvironment dataHome(kUserDataVariable, directory.path());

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
    const ScopedEnvironment home("HOME", directory.path());

    EXPECT_EQ(
        ufeel::EyeTrackingCalibrationProfileStore::createDefault().path(),
        directory.path() / ".local" / "share" / "UFeel" / "eyeTracking-profile-v4.txt"
    );
}
#endif

#ifdef _WIN32
TEST(
    EyeTrackingCalibrationProfileStoreTest, ReadsAUserDataDirectoryOutsideTheAnsiCodePage
)
{
    const TemporaryDirectory directory;
    const auto userData = directory.path() / L"\u65E5\u672C";
    const ScopedEnvironment localAppData("LOCALAPPDATA", userData);

    EXPECT_EQ(
        ufeel::EyeTrackingCalibrationProfileStore::createDefault().path(),
        userData / "UFeel" / "eyeTracking-profile-v4.txt"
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
