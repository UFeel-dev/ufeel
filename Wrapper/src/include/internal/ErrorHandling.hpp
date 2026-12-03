#ifndef INTERNAL_ERRORHANDLING_HPP
#define INTERNAL_ERRORHANDLING_HPP

#include "Utils/Log.hpp"

#include <exception>
#include <string_view>
#include <utility>

namespace ufeel::internal
{

inline void logFailure(
    std::string_view operation, std::string_view reason
) noexcept
{
    logMessage(LogLevel::Error, operation, " failed: ", reason);
}

template <typename Result, typename Function>
auto guarded(
    const char* operation, Result fallback, Function&& function
) noexcept -> Result
{
    try
    {
        return std::forward<Function>(function)();
    }
    catch (const std::exception& exception)
    {
        logFailure(operation, exception.what());
    }
    catch (...)
    {
        logFailure(operation, "unknown exception");
    }

    return fallback;
}

template <typename Function>
void guardedVoid(
    const char* operation, Function&& function
) noexcept
{
    try
    {
        std::forward<Function>(function)();
    }
    catch (const std::exception& exception)
    {
        logFailure(operation, exception.what());
    }
    catch (...)
    {
        logFailure(operation, "unknown exception");
    }
}

} // namespace ufeel::internal

#endif // INTERNAL_ERRORHANDLING_HPP
