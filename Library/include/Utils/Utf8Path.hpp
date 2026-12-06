#ifndef UTILS_UTF8PATH_HPP
#define UTILS_UTF8PATH_HPP

#include <filesystem>
#include <string>
#include <string_view>

[[nodiscard]] auto pathFromUtf8(std::string_view utf8) -> std::filesystem::path;

[[nodiscard]] auto utf8FromPath(const std::filesystem::path& path) -> std::string;

[[nodiscard]] auto narrowPath(const std::filesystem::path& path) -> std::string;

#endif // UTILS_UTF8PATH_HPP
