#include "Adapters/cpp/TestSupport/TemporaryDirectory.hpp"
#include "Utils/Utf8Path.hpp"

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <string>

namespace
{

constexpr const char* kAccentedName = "Caf\xC3\xA9";

} // namespace

TEST(
    Utf8PathTest, KeepsTheUtf8Text
)
{
    const std::string utf8 = std::string("models/") + kAccentedName + "/model.json";
    const auto path = pathFromUtf8(utf8);

    EXPECT_EQ(utf8FromPath(path), utf8);
    EXPECT_EQ(path.filename(), "model.json");
    EXPECT_EQ(utf8FromPath(path.parent_path().filename()), kAccentedName);
}

TEST(
    Utf8PathTest, NarrowPathOpensAFileInAnAccentedDirectory
)
{
    const TemporaryDirectory directory;
    const auto accented = directory.path() / pathFromUtf8(kAccentedName);
    std::filesystem::create_directories(accented);
    const auto file = accented / "model.bin";
    std::ofstream(file) << "model";

    const std::ifstream opened(narrowPath(file));

    EXPECT_TRUE(opened.is_open());
}
