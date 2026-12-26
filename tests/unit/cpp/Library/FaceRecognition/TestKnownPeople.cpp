#include "FaceRecognition/KnownPeople.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace
{

auto axis(
    std::size_t index, float length = 1.0F
) -> FaceEmbedding
{
    FaceEmbedding embedding{};
    embedding.at(index) = length;
    return embedding;
}

auto between(
    std::size_t first, std::size_t second
) -> FaceEmbedding
{
    FaceEmbedding embedding{};
    embedding.at(first) = 1.0F;
    embedding.at(second) = 1.0F;
    return normalized(embedding);
}

auto closest(
    const KnownPeople& people, const FaceEmbedding& embedding
) -> PersonMatch
{
    return people.closest(embedding).value_or(PersonMatch{});
}

class KnownPeopleTest : public ::testing::Test
{
protected:

    void SetUp() override
    {
        std::filesystem::remove_all(directory_);
        std::filesystem::create_directories(directory_);
    }

    void TearDown() override
    {
        std::filesystem::remove_all(directory_);
    }

    [[nodiscard]] auto path() const -> std::string
    {
        return (directory_ / "people.txt").string();
    }

    void write(
        const std::string& content
    ) const
    {
        std::ofstream(path()) << content;
    }

    std::filesystem::path directory_ =
        std::filesystem::temp_directory_path() /
        ("ufeel-people-" +
         std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()));
    KnownPeople people_;
};

} // namespace

TEST_F(
    KnownPeopleTest, KnowsNobodyAtFirst
)
{
    EXPECT_TRUE(people_.empty());
    EXPECT_FALSE(people_.closest(axis(0)).has_value());
}

TEST_F(
    KnownPeopleTest, FindsTheClosestPersonAndItsLead
)
{
    auto const first = people_.add(axis(0, 5.0F));
    auto match = closest(people_, axis(0));
    EXPECT_FLOAT_EQ(match.similarity, 1.0F);
    EXPECT_FLOAT_EQ(match.margin, 1.0F);

    auto const second = people_.add(axis(1));
    EXPECT_NE(first, second);
    match = closest(people_, axis(1));
    EXPECT_EQ(match.id, second);
    EXPECT_FLOAT_EQ(match.margin, 1.0F);

    match = closest(people_, between(0, 1));
    EXPECT_NEAR(match.similarity, 0.707F, 0.001F);
    EXPECT_NEAR(match.margin, 0.0F, 0.001F);
}

TEST_F(
    KnownPeopleTest, NeverReusesAnId
)
{
    auto const first = people_.add(axis(0));
    EXPECT_TRUE(people_.forget(first));
    EXPECT_FALSE(people_.forget(first));
    ASSERT_TRUE(people_.save(path()));

    KnownPeople loaded;
    ASSERT_TRUE(loaded.load(path()));
    EXPECT_TRUE(loaded.empty());
    EXPECT_GT(loaded.add(axis(0)), first);
}

TEST_F(
    KnownPeopleTest, RefinesAKnownPerson
)
{
    auto const id = people_.add(axis(0));
    people_.refine(id, axis(1));
    people_.refine(99, axis(2));

    EXPECT_NEAR(closest(people_, axis(0)).similarity, 0.707F, 0.001F);
    EXPECT_NEAR(closest(people_, axis(1)).similarity, 0.707F, 0.001F);
    EXPECT_FLOAT_EQ(closest(people_, axis(2)).similarity, 0.0F);
}

TEST_F(
    KnownPeopleTest, SavesAndLoads
)
{
    auto const first = people_.add(between(0, 3));
    auto const second = people_.add(axis(7));
    ASSERT_TRUE(people_.save(path()));

    KnownPeople loaded;
    ASSERT_TRUE(loaded.load(path()));
    EXPECT_EQ(loaded.ids(), (std::vector<std::uint32_t>{first, second}));
    EXPECT_NEAR(closest(loaded, between(0, 3)).similarity, 1.0F, 0.0001F);
}

#ifndef _WIN32
TEST_F(
    KnownPeopleTest, OnlyTheOwnerCanReadTheFile
)
{
    people_.add(axis(0));
    ASSERT_TRUE(people_.save(path()));

    EXPECT_EQ(
        std::filesystem::status(path()).permissions(),
        std::filesystem::perms::owner_read | std::filesystem::perms::owner_write
    );
}
#endif

TEST_F(
    KnownPeopleTest, LoadsALargeCrowd
)
{
    constexpr std::size_t crowd = 1500;
    for (std::size_t i = 0; i < crowd; ++i)
    {
        people_.add(axis(i % FaceEmbedding{}.size()));
    }
    ASSERT_TRUE(people_.save(path()));

    KnownPeople loaded;

    EXPECT_TRUE(loaded.load(path()));
    EXPECT_EQ(loaded.ids().size(), crowd);
}

TEST_F(
    KnownPeopleTest, KeepsItsPeopleWhenTheFileIsUnusable
)
{
    people_.add(axis(0));
    EXPECT_FALSE(people_.load(path()));

    write("something else");
    EXPECT_FALSE(people_.load(path()));
    write("UFEEL_PEOPLE_V1\nanother_model\n2 0\n");
    EXPECT_FALSE(people_.load(path()));
    write("UFEEL_PEOPLE_V1\nsface_2021dec_int8\n2 1\n1 0.5 0.5\n");
    EXPECT_FALSE(people_.load(path()));
    write("UFEEL_PEOPLE_V1\nsface_2021dec_int8\n2 4000000000\n");
    EXPECT_FALSE(people_.load(path()));

    EXPECT_EQ(people_.ids().size(), 1U);
}

TEST(
    FaceEmbeddingTest, AnEmptyEmbeddingStaysEmpty
)
{
    EXPECT_EQ(normalized(FaceEmbedding{}), FaceEmbedding{});
}
