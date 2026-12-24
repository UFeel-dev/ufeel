#include "Utils/ProfileFile.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <ios>
#include <istream>
#include <ostream>
#include <string>
#include <system_error>

namespace
{

class ProfileFileTest : public ::testing::Test
{
protected:

    void SetUp() override
    {
        std::filesystem::create_directories(directory_);
    }

    void TearDown() override
    {
        std::error_code error;
        std::filesystem::remove_all(directory_, error);
    }

    [[nodiscard]] auto path() const -> std::filesystem::path
    {
        return directory_ / "profile.txt";
    }

    [[nodiscard]] static auto read(
        const std::filesystem::path& file
    ) -> std::string
    {
        std::string content;
        EXPECT_TRUE(readProfileFile(file, [&content](std::istream& input) -> bool {
            return static_cast<bool>(input >> content) && content.starts_with("valid");
        }));
        return content;
    }

    [[nodiscard]] static auto write(
        const std::filesystem::path& file, const std::string& content
    ) -> bool
    {
        return writeProfileFile(file, [&content](std::ostream& output) -> void {
            output << content;
        });
    }

private:

    std::filesystem::path directory_ =
        std::filesystem::temp_directory_path() /
        (std::string("ufeel-profile-file-") +
         ::testing::UnitTest::GetInstance()->current_test_info()->name() + "-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
};

} // namespace

TEST_F(
    ProfileFileTest, ReplacesTheProfileWithoutLeavingTemporaryFiles
)
{
    ASSERT_TRUE(write(path(), "valid-first"));
    ASSERT_TRUE(write(path(), "valid-second"));

    EXPECT_EQ(read(path()), "valid-second");
    EXPECT_FALSE(std::filesystem::exists(profileTemporaryPath(path())));
    EXPECT_FALSE(std::filesystem::exists(profileBackupPath(path())));
}

TEST_F(
    ProfileFileTest, FallsBackToTheBackupWhenTheProfileIsUnreadable
)
{
    std::ofstream(profileBackupPath(path())) << "valid-backup";
    std::ofstream(path()) << "corrupted";

    EXPECT_EQ(read(path()), "valid-backup");
}

TEST_F(
    ProfileFileTest, ReportsMissingProfilesAndUnwritableDirectories
)
{
    EXPECT_FALSE(readProfileFile(path(), [](std::istream&) -> bool { return true; }));
    EXPECT_FALSE(write(path() / "inside-a-missing-directory.txt", "valid"));
}

TEST_F(
    ProfileFileTest, KeepsThePreviousProfileWhenWritingFails
)
{
    ASSERT_TRUE(write(path(), "valid-first"));

    EXPECT_FALSE(writeProfileFile(path(), [](std::ostream& output) -> void {
        output.setstate(std::ios::failbit);
    }));

    EXPECT_EQ(read(path()), "valid-first");
    EXPECT_FALSE(std::filesystem::exists(profileTemporaryPath(path())));
}

TEST_F(
    ProfileFileTest, KeepsThePreviousProfileWhenTheBackupCannotBeReplaced
)
{
    ASSERT_TRUE(write(path(), "valid-first"));
    std::filesystem::create_directories(profileBackupPath(path()) / "occupied");

    EXPECT_FALSE(write(path(), "valid-second"));

    EXPECT_EQ(read(path()), "valid-first");
    EXPECT_FALSE(std::filesystem::exists(profileTemporaryPath(path())));
}

TEST_F(
    ProfileFileTest, WritesNothingWhenTheTemporaryFileCannotBeReplaced
)
{
    ASSERT_TRUE(write(path(), "valid-first"));
    std::filesystem::create_directories(profileTemporaryPath(path()) / "occupied");

    EXPECT_FALSE(write(path(), "valid-second"));

    EXPECT_EQ(read(path()), "valid-first");
}

#ifndef _WIN32
TEST_F(
    ProfileFileTest, LetsOnlyTheOwnerReadPrivateProfiles
)
{
    ASSERT_TRUE(writeProfileFile(
        path(), [](std::ostream& output) -> void { output << "valid"; }, ProfileAccess::OwnerOnly
    ));

    EXPECT_EQ(
        std::filesystem::status(path()).permissions(),
        std::filesystem::perms::owner_read | std::filesystem::perms::owner_write
    );
}
#endif
