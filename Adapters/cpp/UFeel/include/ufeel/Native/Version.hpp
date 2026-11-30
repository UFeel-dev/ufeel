#ifndef UFEEL_NATIVE_VERSION_HPP
#define UFEEL_NATIVE_VERSION_HPP

#include <string>
#include <string_view>

namespace ufeel
{

/** The native library version this adapter was written for. */
inline constexpr std::string_view requiredNativeVersion = "2.1.0";

/** Same major version, and a minor version at least the required one. */
[[nodiscard]] auto isCompatibleNativeVersion(
    std::string_view native, std::string_view required = requiredNativeVersion
) -> bool;

/** Throws ufeel::Error when the loaded native library is not compatible. */
void requireCompatibleNativeVersion();

[[nodiscard]] auto nativeVersion() -> std::string;

} // namespace ufeel

#endif // UFEEL_NATIVE_VERSION_HPP
