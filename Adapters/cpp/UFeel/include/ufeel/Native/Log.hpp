#ifndef UFEEL_NATIVE_LOG_HPP
#define UFEEL_NATIVE_LOG_HPP

#include "ufeel.h"

#include <cstdint>
#include <functional>
#include <string_view>

namespace ufeel
{

enum class LogLevel : std::uint8_t
{
    Debug = UFEEL_LOG_LEVEL_DEBUG,
    Info = UFEEL_LOG_LEVEL_INFO,
    Warning = UFEEL_LOG_LEVEL_WARNING,
    Error = UFEEL_LOG_LEVEL_ERROR,
};

using LogHandler = std::function<void(LogLevel level, std::string_view message)>;

/** Receives the native library messages, from any thread. An empty handler restores stderr. */
void setLogHandler(LogHandler handler);

} // namespace ufeel

#endif // UFEEL_NATIVE_LOG_HPP
