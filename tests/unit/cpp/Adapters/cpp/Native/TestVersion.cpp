#include "ufeel/Native/Version.hpp"

#include <gtest/gtest.h>
#include <string>

#ifndef UFEEL_TEST_VERSION
#define UFEEL_TEST_VERSION ""
#endif // UFEEL_TEST_VERSION

TEST(
    VersionTest, AcceptsTheSameMajorWithAnEqualOrLaterMinor
)
{
    EXPECT_TRUE(ufeel::isCompatibleNativeVersion("2.0.0", "2.0.0"));
    EXPECT_TRUE(ufeel::isCompatibleNativeVersion("2.3.1", "2.1.0"));
    EXPECT_TRUE(ufeel::isCompatibleNativeVersion("2.1.0-rc.1", "2.1.4"));
}

TEST(
    VersionTest, RejectsOtherMajorsOlderMinorsAndMalformedVersions
)
{
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("1.9.0", "2.0.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("3.0.0", "2.0.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("2.0.9", "2.1.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("", "2.0.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("two.zero", "2.0.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("2", "2.0.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("2.", "2.0.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("99999999999.0.0", "2.0.0"));
    EXPECT_FALSE(ufeel::isCompatibleNativeVersion("2.0.0", ""));
}

TEST(
    VersionTest, AdapterRequiresTheVersionOfThisRepository
)
{
    EXPECT_EQ(std::string(ufeel::requiredNativeVersion), UFEEL_TEST_VERSION);
    EXPECT_EQ(ufeel::nativeVersion(), UFEEL_TEST_VERSION);
    EXPECT_NO_THROW(ufeel::requireCompatibleNativeVersion());
}
