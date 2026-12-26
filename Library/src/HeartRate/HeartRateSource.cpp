#include "HeartRate/HeartRateSource.hpp"

#include "HeartRate/UFeelHeartRateStatus.hpp"

#include <chrono>
#include <mutex>

LatestReading::LatestReading(
    std::chrono::seconds staleAfter
)
    : staleAfter_(staleAfter)
{
}

void LatestReading::set(
    HeartRateResult result, Clock::time_point now
)
{
    std::scoped_lock const lock(mutex_);
    result_ = result;
    time_ = now;
    hasData_ = true;
}

void LatestReading::clear()
{
    std::scoped_lock const lock(mutex_);
    hasData_ = false;
}

auto LatestReading::get(
    Clock::time_point now
) const -> HeartRateResult
{
    std::scoped_lock const lock(mutex_);

    if (!hasData_ || now - time_ > staleAfter_)
    {
        return {.bpm = 0, .status = HeartRateStatus::NoData};
    }

    return result_;
}
