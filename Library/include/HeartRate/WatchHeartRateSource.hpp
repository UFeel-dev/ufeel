#ifndef HEARTRATE_WATCHHEARTRATESOURCE_HPP
#define HEARTRATE_WATCHHEARTRATESOURCE_HPP

#include "HeartRate/HeartRateSource.hpp"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>

/** Reads "BPM" or "CODE:BPM" UDP packets. With a pairing code, only "CODE:BPM" packets with that
 * code are read, from the first sender until it is silent for kPairedSenderTimeout. */
class WatchHeartRateSource final : public HeartRateSource
{
public:

    static constexpr std::uint16_t kDefaultPort = 9999;
    static constexpr std::chrono::seconds kPairedSenderTimeout{10};

    explicit WatchHeartRateSource(std::uint16_t port = kDefaultPort);

    WatchHeartRateSource(const WatchHeartRateSource&) = delete;
    WatchHeartRateSource(WatchHeartRateSource&&) = delete;
    auto operator=(const WatchHeartRateSource&) -> WatchHeartRateSource& = delete;
    auto operator=(WatchHeartRateSource&&) -> WatchHeartRateSource& = delete;
    ~WatchHeartRateSource() override;

    [[nodiscard]]
    auto read() const -> HeartRateResult override;

    void setPairingCode(std::string_view code) override;

    [[nodiscard]]
    auto port() const -> std::uint16_t;

private:

    void run(const std::stop_token& stop);
    [[nodiscard]] auto accept(std::string_view packet, std::uint32_t sender)
        -> std::optional<std::uint32_t>;

#ifdef _WIN32
    using NativeSocket = std::uintptr_t;
#else
    using NativeSocket = int;
#endif
    static constexpr NativeSocket kNoSocket = static_cast<NativeSocket>(-1);

    NativeSocket socket_{kNoSocket};
    std::uint16_t port_{0};
    LatestReading latest_;
    std::mutex pairingMutex_;
    std::string pairingCode_;
    std::optional<std::uint32_t> pairedSender_;
    LatestReading::Clock::time_point pairedSenderSeen_;
    std::jthread worker_;
};

#endif // HEARTRATE_WATCHHEARTRATESOURCE_HPP
