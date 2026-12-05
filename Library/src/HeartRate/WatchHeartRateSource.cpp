#include "HeartRate/WatchHeartRateSource.hpp"

#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Utils/Log.hpp"

#include <arpa/inet.h>
#include <array>
#include <asm-generic/socket.h>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <netinet/in.h>
#include <optional>
#include <poll.h>
#include <stop_token>
#include <string>
#include <string_view>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <system_error>
#include <thread>
#include <unistd.h>

namespace
{

constexpr std::uint32_t kMinBpm = 20;
constexpr std::uint32_t kMaxBpm = 250;
constexpr int kPollTimeoutMs = 200;

auto parseBpm(
    std::string_view text
) -> std::optional<std::uint32_t>
{
    std::uint32_t bpm = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), bpm);
    if (ec != std::errc{} || bpm < kMinBpm || bpm > kMaxBpm)
    {
        return std::nullopt;
    }
    return bpm;
}

auto describeAddress(
    std::uint32_t address
) -> std::string
{
    std::array<char, INET_ADDRSTRLEN> text{};
    const in_addr native{.s_addr = address};
    return ::inet_ntop(AF_INET, &native, text.data(), text.size()) != nullptr ? text.data() : "?";
}

} // namespace

WatchHeartRateSource::WatchHeartRateSource(
    std::uint16_t port
)
{
    socket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_ < 0)
    {
        logMessage(LogLevel::Error, "Cannot create the heart-rate UDP socket");
        return;
    }

    int const reuse = 1;
    ::setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (::bind(socket_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
    {
        logMessage(LogLevel::Error, "Cannot bind the heart-rate UDP port ", port);
        ::close(socket_);
        socket_ = -1;
        return;
    }

    socklen_t addressLength = sizeof(addr);
    if (::getsockname(socket_, reinterpret_cast<sockaddr*>(&addr), &addressLength) == 0)
    {
        port_ = ntohs(addr.sin_port);
    }

    worker_ = std::jthread([this](const std::stop_token& stop) -> void { run(stop); });
}

WatchHeartRateSource::~WatchHeartRateSource()
{
    worker_.request_stop();
    if (worker_.joinable())
    {
        worker_.join();
    }

    if (socket_ >= 0)
    {
        ::close(socket_);
    }
}

auto WatchHeartRateSource::read() const -> HeartRateResult
{
    return latest_.get();
}

void WatchHeartRateSource::setPairingCode(
    std::string_view code
)
{
    const std::scoped_lock lock(pairingMutex_);
    pairingCode_ = code;
    pairedSender_.reset();
}

auto WatchHeartRateSource::port() const -> std::uint16_t
{
    return port_;
}

auto WatchHeartRateSource::accept(
    std::string_view packet, std::uint32_t sender
) -> std::optional<std::uint32_t>
{
    const auto separator = packet.find(':');
    const auto code =
        separator == std::string_view::npos ? std::string_view() : packet.substr(0, separator);
    const auto bpm =
        parseBpm(separator == std::string_view::npos ? packet : packet.substr(separator + 1));
    if (!bpm)
    {
        return std::nullopt;
    }

    const std::scoped_lock lock(pairingMutex_);
    if (pairingCode_.empty())
    {
        return bpm;
    }
    if (separator == std::string_view::npos || code != pairingCode_)
    {
        return std::nullopt;
    }

    const auto now = LatestReading::Clock::now();
    if (pairedSender_ != sender)
    {
        if (pairedSender_ && now - pairedSenderSeen_ < kPairedSenderTimeout)
        {
            return std::nullopt;
        }
        pairedSender_ = sender;
        logMessage(LogLevel::Info, "Heart-rate watch paired: ", describeAddress(sender));
    }
    pairedSenderSeen_ = now;
    return bpm;
}

void WatchHeartRateSource::run(
    const std::stop_token& stop
)
{
    std::array<char, 32> buffer{};

    while (!stop.stop_requested())
    {
        pollfd pfd{
            .fd = socket_,
            .events = POLLIN,
            .revents = 0,
        };

        if (::poll(&pfd, 1, kPollTimeoutMs) <= 0)
        {
            continue;
        }

        sockaddr_in sender{};
        socklen_t senderLength = sizeof(sender);
        ssize_t const size = ::recvfrom(
            socket_,
            buffer.data(),
            buffer.size(),
            0,
            reinterpret_cast<sockaddr*>(&sender),
            &senderLength
        );
        if (size <= 0)
        {
            continue;
        }

        const auto bpm = accept(
            std::string_view(buffer.data(), static_cast<std::size_t>(size)), sender.sin_addr.s_addr
        );
        if (!bpm)
        {
            continue;
        }

        latest_.set({
            .bpm = *bpm,
            .status = HeartRateStatus::Valid,
        });
    }
}
