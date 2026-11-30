#include "ufeel/Native/Version.hpp"

#include "ufeel.h"
#include "ufeel/Model/Status.hpp"
#include "ufeel/Native/Error.hpp"

#include <charconv>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace ufeel
{

namespace
{

struct MajorMinor
{
    int major = 0;
    int minor = 0;
};

auto parseNumber(
    std::string_view& text
) -> std::optional<int>
{
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc() || end == text.data())
    {
        return std::nullopt;
    }
    text.remove_prefix(static_cast<std::size_t>(end - text.data()));
    return value;
}

auto parse(
    std::string_view version
) -> std::optional<MajorMinor>
{
    const auto major = parseNumber(version);
    if (!major || !version.starts_with('.'))
    {
        return std::nullopt;
    }
    version.remove_prefix(1);
    const auto minor = parseNumber(version);
    if (!minor)
    {
        return std::nullopt;
    }
    return MajorMinor{.major = *major, .minor = *minor};
}

} // namespace

auto isCompatibleNativeVersion(
    std::string_view native, std::string_view required
) -> bool
{
    const auto loaded = parse(native);
    const auto expected = parse(required);
    return loaded && expected && loaded->major == expected->major &&
           loaded->minor >= expected->minor;
}

auto nativeVersion() -> std::string
{
    const char* version = ufeel_get_version();
    return version != nullptr ? std::string(version) : std::string();
}

void requireCompatibleNativeVersion()
{
    const std::string loaded = nativeVersion();
    if (!isCompatibleNativeVersion(loaded))
    {
        throw Error(
            Status::InvalidState,
            "load the native library",
            "the library is version " + loaded + ", this adapter needs " +
                std::string(requiredNativeVersion) +
                " or a later minor version: update both together"
        );
    }
}

} // namespace ufeel
