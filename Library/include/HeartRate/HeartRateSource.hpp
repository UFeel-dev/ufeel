#ifndef HEARTRATE_HEARTRATESOURCE_HPP
#define HEARTRATE_HEARTRATESOURCE_HPP

#include "UFeelHeartRateStatus.hpp"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string_view>

struct HeartRateResult
{
    std::uint32_t bpm;
    HeartRateStatus status;
};

inline constexpr std::uint32_t MINIMUM_BPM = 20;
inline constexpr std::uint32_t MAXIMUM_BPM = 250;

class HeartRateSource
{
public:

    HeartRateSource() = default;

    virtual ~HeartRateSource() = default;

    HeartRateSource(const HeartRateSource&) = delete;
    auto operator=(const HeartRateSource&) -> HeartRateSource& = delete;
    HeartRateSource(HeartRateSource&&) = delete;
    auto operator=(HeartRateSource&&) -> HeartRateSource& = delete;

    [[nodiscard]]
    virtual auto read() const -> HeartRateResult = 0;

    virtual void setPairingCode(
        std::string_view /*code*/
    )
    {
    }

    [[nodiscard]] virtual auto variability() const -> std::optional<double>
    {
        return std::nullopt;
    }
};

class LatestReading
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::seconds kStaleAfter{5};

    explicit LatestReading(std::chrono::seconds staleAfter = kStaleAfter);

    void set(HeartRateResult result, Clock::time_point now = Clock::now());
    void clear();

    [[nodiscard]]
    auto get(Clock::time_point now = Clock::now()) const -> HeartRateResult;

private:

    mutable std::mutex mutex_;
    std::chrono::seconds staleAfter_;
    HeartRateResult result_{};
    Clock::time_point time_;
    bool hasData_{false};
};

#endif // HEARTRATE_HEARTRATESOURCE_HPP
