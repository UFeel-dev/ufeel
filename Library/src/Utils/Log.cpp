#include "Utils/Log.hpp"

#include <iostream>
#include <mutex>
#include <shared_mutex>
#include <string_view>
#include <utility>

namespace
{

auto handlerMutex() -> std::shared_mutex&
{
    static std::shared_mutex mutex;
    return mutex;
}

auto currentHandler() -> LogHandler&
{
    static LogHandler handler;
    return handler;
}

constexpr auto label(
    LogLevel level
) noexcept -> std::string_view
{
    switch (level)
    {
    case LogLevel::Debug:
        return "debug";
    case LogLevel::Info:
        return "info";
    case LogLevel::Warning:
        return "warning";
    case LogLevel::Error:
        return "error";
    }
    return "log";
}

void writeToStderr(
    LogLevel level, std::string_view message
) noexcept
{
    std::cerr << "[UFeel] " << label(level) << ": " << message << '\n';
}

} // namespace

void setLogHandler(
    LogHandler handler
)
{
    const std::unique_lock lock(handlerMutex());
    currentHandler() = std::move(handler);
}

void logMessage(
    LogLevel level, std::string_view message
) noexcept
{
    try
    {
        const std::shared_lock lock(handlerMutex());
        if (const auto& handler = currentHandler())
        {
            handler(level, message);
            return;
        }
    }
    catch (...)
    {
        writeToStderr(LogLevel::Error, "The log handler failed");
    }

    writeToStderr(level, message);
}
