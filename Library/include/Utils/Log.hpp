#ifndef UTILS_LOG_HPP
#define UTILS_LOG_HPP

#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <sstream>
#include <string_view>

enum class LogLevel : std::uint8_t
{
    Debug,
    Info,
    Warning,
    Error,
};

using LogHandler = std::function<void(LogLevel, std::string_view)>;

/** An empty handler restores stderr. Returns once no call to the previous handler runs. */
void setLogHandler(LogHandler handler);

void logMessage(LogLevel level, std::string_view message) noexcept;

template <typename Part>
auto loggable(
    const Part& part
) -> Part
{
    return part;
}

template <std::size_t Size>
auto loggable(
    const char (&part)[Size]
) -> std::string_view
{
    return {static_cast<const char*>(part), Size - 1};
}

template <typename... Parts>
    requires(sizeof...(Parts) >= 2)
void logMessage(
    LogLevel level, const Parts&... parts
) noexcept
{
    try
    {
        std::ostringstream message;
        ((message << loggable(parts)), ...);
        logMessage(level, message.str());
    }
    catch (const std::exception&)
    {
        logMessage(level, "A log message could not be built");
    }
}

#endif // UTILS_LOG_HPP
