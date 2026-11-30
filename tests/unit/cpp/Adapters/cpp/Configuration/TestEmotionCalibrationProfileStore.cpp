#include "Adapters/cpp/TestSupport/FakeProcessor.hpp"
#include "Adapters/cpp/TestSupport/TemporaryDirectory.hpp"
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Configuration/ProfileStorage.hpp"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>

TEST(
    EmotionCalibrationProfileStoreTest, LoadsSavesAndRemovesTheProfile
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::EmotionCalibrationProfileStore profiles(directory.path() / "a" / "profile.txt");

    EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Missing);
    EXPECT_TRUE(profiles.save(processor));
    std::ofstream(profiles.path()) << "profile";
    std::ofstream(profiles.path().string() + ".bak") << "backup";
    EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Loaded);

    backend->emotionProfileLoaded = false;
    EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Invalid);
    backend->emotionProfileSaved = false;
    EXPECT_FALSE(profiles.save(processor));

    EXPECT_TRUE(profiles.remove());
    EXPECT_FALSE(std::filesystem::exists(profiles.path()));
    EXPECT_FALSE(std::filesystem::exists(profiles.path().string() + ".bak"));
    EXPECT_TRUE(profiles.remove());
}

TEST(
    EmotionCalibrationProfileStoreTest, KeepsItsOwnFileNextToTheEyeTrackingProfile
)
{
    const auto path = ufeel::EmotionCalibrationProfileStore::createDefault().path();

    EXPECT_EQ(path.filename(), "emotion-profile-v1.txt");
    EXPECT_EQ(path.parent_path(), ufeel::userDataDirectory() / "UFeel");
}

TEST(
    EmotionCalibrationProfileStoreTest, LoadsTheLeftoversOfAnInterruptedSave
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::EmotionCalibrationProfileStore profiles(directory.path() / "profile.txt");

    for (const char* suffix : {".tmp", ".bak"})
    {
        const auto leftover = profiles.path().string() + suffix;
        std::ofstream(leftover) << "profile";
        EXPECT_EQ(profiles.load(processor), ufeel::ProfileLoadResult::Loaded) << suffix;
        std::filesystem::remove(leftover);
    }
}
