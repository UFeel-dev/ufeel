#include "Utils/Utf8Path.hpp"

#include <filesystem>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <optional>
#include <windows.h>
#endif

#ifdef _WIN32
namespace
{

auto toAnsi(
    std::wstring_view wide
) -> std::optional<std::string>
{
    if (wide.empty())
    {
        return std::string();
    }
    const int wideLength = static_cast<int>(wide.size());
    BOOL lossy = FALSE;
    const int size = ::WideCharToMultiByte(
        CP_ACP, WC_NO_BEST_FIT_CHARS, wide.data(), wideLength, nullptr, 0, nullptr, &lossy
    );
    if (size == 0 || lossy != FALSE)
    {
        return std::nullopt;
    }
    std::string ansi(static_cast<std::size_t>(size), '\0');
    ::WideCharToMultiByte(
        CP_ACP, WC_NO_BEST_FIT_CHARS, wide.data(), wideLength, ansi.data(), size, nullptr, nullptr
    );
    return ansi;
}

auto shortPath(
    const std::wstring& path
) -> std::optional<std::wstring>
{
    const DWORD size = ::GetShortPathNameW(path.c_str(), nullptr, 0);
    if (size == 0)
    {
        return std::nullopt;
    }
    std::wstring shortened(size, L'\0');
    const DWORD length = ::GetShortPathNameW(path.c_str(), shortened.data(), size);
    if (length == 0 || length >= size)
    {
        return std::nullopt;
    }
    shortened.resize(length);
    return shortened;
}

} // namespace
#endif

auto pathFromUtf8(
    std::string_view utf8
) -> std::filesystem::path
{
    return {std::u8string(utf8.begin(), utf8.end())};
}

auto utf8FromPath(
    const std::filesystem::path& path
) -> std::string
{
    const std::u8string utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

auto narrowPath(
    const std::filesystem::path& path
) -> std::string
{
#ifdef _WIN32
    if (::GetACP() == CP_UTF8)
    {
        return utf8FromPath(path);
    }
    if (auto ansi = toAnsi(path.native()))
    {
        return *ansi;
    }
    if (const auto shortened = shortPath(path.native()))
    {
        if (auto ansi = toAnsi(*shortened))
        {
            return *ansi;
        }
    }
    return utf8FromPath(path);
#else
    return path.string();
#endif
}
