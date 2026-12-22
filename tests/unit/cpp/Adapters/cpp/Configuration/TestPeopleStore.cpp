#include "Adapters/cpp/TestSupport/FakeProcessor.hpp"
#include "Adapters/cpp/TestSupport/TemporaryDirectory.hpp"
#include "ufeel/Configuration/PeopleStore.hpp"
#include "ufeel/Configuration/ProfileStorage.hpp"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>

TEST(
    PeopleStoreTest, LoadsAndSavesThePeople
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::PeopleStore store(directory.path() / "a" / "people.txt");

    EXPECT_EQ(store.load(processor), ufeel::ProfileLoadResult::Missing);
    EXPECT_TRUE(store.save(processor));
    std::ofstream(store.path()) << "people";
    EXPECT_EQ(store.load(processor), ufeel::ProfileLoadResult::Loaded);
    EXPECT_EQ(backend->peoplePath, store.path().string());

    backend->peopleFileWorks = false;
    EXPECT_EQ(store.load(processor), ufeel::ProfileLoadResult::Invalid);
    EXPECT_FALSE(store.save(processor));
}

TEST(
    PeopleStoreTest, KeepsTheCalibrationsOfEachPersonApart
)
{
    const TemporaryDirectory directory;
    auto [backend, processor] = makeFakeProcessor();
    const ufeel::PeopleStore store(directory.path() / "people.txt");
    ASSERT_TRUE(store.emotionProfile(1).save(processor));
    ASSERT_TRUE(store.eyeTrackingProfile(2).save(processor));
    std::ofstream(store.path()) << "people";
    std::ofstream(store.emotionProfile(1).path()) << "profile";
    std::ofstream(store.eyeTrackingProfile(2).path()) << "profile";

    EXPECT_TRUE(store.removeProfiles(1));
    EXPECT_FALSE(std::filesystem::exists(store.emotionProfile(1).path()));
    EXPECT_TRUE(std::filesystem::exists(store.eyeTrackingProfile(2).path()));

    EXPECT_TRUE(store.remove());
    EXPECT_TRUE(std::filesystem::is_empty(directory.path()));
    EXPECT_THROW(static_cast<void>(store.emotionProfile(0)), std::invalid_argument);
}

TEST(
    PeopleStoreTest, NamesAPersonUntilTheyAreRemoved
)
{
    const TemporaryDirectory directory;
    const ufeel::PeopleStore store(directory.path() / "people.txt");
    EXPECT_EQ(store.name(1), "");
    EXPECT_TRUE(store.setName(1, ""));

    EXPECT_TRUE(store.setName(1, "Zo\u00e9"));
    EXPECT_EQ(store.name(1), "Zo\u00e9");
    EXPECT_EQ(store.name(2), "");
    EXPECT_TRUE(store.setName(1, ""));
    EXPECT_EQ(store.name(1), "");

    EXPECT_TRUE(store.setName(1, "Alex"));
    EXPECT_TRUE(store.removeProfiles(1));
    EXPECT_EQ(store.name(1), "");

    ASSERT_TRUE(std::filesystem::remove(directory.path() / "People"));
    std::ofstream(directory.path() / "People") << "a file instead of the folder";
    EXPECT_FALSE(store.setName(1, "Alex"));
}

TEST(
    PeopleStoreTest, KeepsItsFileNextToTheSharedProfiles
)
{
    EXPECT_EQ(
        ufeel::PeopleStore::createDefault().path(),
        ufeel::userDataDirectory() / "UFeel" / "people-v1.txt"
    );
}
