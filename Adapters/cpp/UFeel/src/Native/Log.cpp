#include "ufeel/Native/Log.hpp"

#include "ufeel.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <string_view>
#include <utility>

namespace ufeel
{

namespace
{

void forward(
    std::int32_t level, const char* message, void* userData
)
{
    (*static_cast<const LogHandler*>(userData))(
        static_cast<LogLevel>(level), message != nullptr ? message : std::string_view()
    );
}

} // namespace

void setLogHandler(
    LogHandler handler
)
{
    static std::mutex mutex;
    static std::unique_ptr<LogHandler> current;

    const std::scoped_lock lock(mutex);
    auto next = handler ? std::make_unique<LogHandler>(std::move(handler)) : nullptr;
    ufeel_set_log_callback(next ? &forward : nullptr, next.get());
    current = std::move(next);
}

} // namespace ufeel
