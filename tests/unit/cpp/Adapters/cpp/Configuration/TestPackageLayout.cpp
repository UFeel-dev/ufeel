#include "Adapters/cpp/TestSupport/TemporaryDirectory.hpp"
#include "ufeel/Configuration/PackageLayout.hpp"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <stdexcept>

namespace
{

void createSpeechModels(
    const std::filesystem::path& root
)
{
    const auto speech = root / "models" / "SpeechToText";
    std::filesystem::create_directories(speech / "vosk-model-small-fr-0.10");
    std::filesystem::create_directories(speech / "vosk-model-small-fr-0.22");
    std::filesystem::create_directories(speech / "vosk-model-small-en-us-0.15");
    std::filesystem::create_directories(speech / "vosk-model-fr-9.99");
    std::ofstream(speech / "vosk-model-small-fr-9.99") << "not a directory";
}

} // namespace

TEST(
    PackageLayoutTest, SelectsTheLatestSpeechModelOfTheLanguage
)
{
    const TemporaryDirectory package;
    createSpeechModels(package.path());
    const auto models = package.path() / "models";

    const auto french = ufeel::PackageLayout::fromRoot(package.path());
    const auto english =
        ufeel::PackageLayout::fromRoot(package.path(), ufeel::SpeechLanguage::English);

    EXPECT_EQ(french.rootDirectory, package.path());
    EXPECT_EQ(french.modelDirectory, models);
    EXPECT_EQ(french.speechModelPath, models / "SpeechToText" / "vosk-model-small-fr-0.22");
    EXPECT_EQ(english.speechModelPath, models / "SpeechToText" / "vosk-model-small-en-us-0.15");
}

TEST(
    PackageLayoutTest, HasNoSpeechModelPathWithoutASpeechModel
)
{
    const TemporaryDirectory package;
    createSpeechModels(package.path());

    const auto german =
        ufeel::PackageLayout::fromRoot(package.path(), ufeel::SpeechLanguage::German);

    EXPECT_TRUE(german.speechModelPath.empty());
}

TEST(
    PackageLayoutTest, FindsTheSpeechModelOfAnotherLanguage
)
{
    const TemporaryDirectory package;
    createSpeechModels(package.path());
    const auto speech = package.path() / "models" / "SpeechToText";

    const auto layout = ufeel::PackageLayout::fromRoot(package.path());

    EXPECT_EQ(
        layout.speechModelPathFor(ufeel::SpeechLanguage::English),
        speech / "vosk-model-small-en-us-0.15"
    );
    EXPECT_EQ(layout.speechModelPathFor(ufeel::SpeechLanguage::French), layout.speechModelPath);
    EXPECT_TRUE(layout.speechModelPathFor(ufeel::SpeechLanguage::German).empty());
}

TEST(
    PackageLayoutTest, UsesTheRootWithoutAModelDirectory
)
{
    const TemporaryDirectory package;

    const auto layout = ufeel::PackageLayout::fromRoot(package.path());

    EXPECT_EQ(layout.modelDirectory, package.path());
    EXPECT_TRUE(layout.speechModelPath.empty());
}

TEST(
    PackageLayoutTest, FromReleaseUsesThePackageOfThisPlatform
)
{
    const TemporaryDirectory release;
    for (const auto* platform : {"linux", "windows", "macos"})
    {
        std::filesystem::create_directories(release.path() / platform / "models");
    }
#ifdef _WIN32
    const auto expected = release.path() / "windows";
#else
#ifdef __APPLE__
    const auto expected = release.path() / "macos";
#else
    const auto expected = release.path() / "linux";
#endif
#endif

    const auto layout = ufeel::PackageLayout::fromRelease(release.path());

    EXPECT_EQ(layout.rootDirectory, expected);
    EXPECT_EQ(layout.modelDirectory, expected / "models");
}

TEST(
    PackageLayoutTest, RejectsMissingPackages
)
{
    const TemporaryDirectory package;

    EXPECT_THROW(
        static_cast<void>(ufeel::PackageLayout::fromRoot(package.path() / "missing")),
        std::filesystem::filesystem_error
    );
    EXPECT_THROW(static_cast<void>(ufeel::PackageLayout::fromRoot("")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ufeel::PackageLayout::fromRelease("")), std::invalid_argument);
}
