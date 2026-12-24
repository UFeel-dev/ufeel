#include "HeartRate/WatchHeartRateSource.hpp"

#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Utils/Log.hpp"

#include <array>
#include <charconv>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#endif

#ifdef _WIN32
#include <inaddr.h>
#include <minwindef.h>
#include <ws2def.h>
#include <ws2ipdef.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <asm-generic/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace
{

constexpr int kPollTimeoutMs = 200;

auto parseBpm(
    std::string_view text
) -> std::optional<std::uint32_t>
{
    std::uint32_t bpm = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), bpm);
    const std::string_view rest(ptr, static_cast<std::size_t>(text.data() + text.size() - ptr));
    if (ec != std::errc{} || rest.find_first_not_of(" \r\n") != std::string_view::npos ||
        bpm < MINIMUM_BPM || bpm > MAXIMUM_BPM)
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
    in_addr native{};
    native.s_addr = address;
    return ::inet_ntop(AF_INET, &native, text.data(), text.size()) != nullptr ? text.data() : "?";
}

#ifdef _WIN32
using BufferLength = int;

auto startWinsock() -> bool
{
    WSADATA data{};
    return ::WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

void closeSocket(
    SOCKET socket
)
{
    ::closesocket(socket);
}

auto pollSocket(
    pollfd& descriptor
) -> int
{
    return ::WSAPoll(&descriptor, 1, kPollTimeoutMs);
}
#else
using BufferLength = std::size_t;

void closeSocket(
    int socket
)
{
    ::close(socket);
}

auto pollSocket(
    pollfd& descriptor
) -> int
{
    return ::poll(&descriptor, 1, kPollTimeoutMs);
}
#endif

} // namespace

WatchHeartRateSource::WatchHeartRateSource(
    std::uint16_t port
)
    : wantedPort_(port)
{
#ifdef _WIN32
    static const bool winsockStarted = startWinsock();
    if (!winsockStarted)
    {
        logMessage(LogLevel::Error, "Cannot start Winsock for the heart-rate UDP socket");
        return;
    }
#endif

    if (!openPort(port))
    {
        logMessage(LogLevel::Error, "Cannot open the heart-rate UDP port ", port, ", still trying");
    }

    worker_ = std::jthread([this](const std::stop_token& stop) -> void { run(stop); });
}

auto WatchHeartRateSource::openPort(
    std::uint16_t port
) -> bool
{
    const NativeSocket opened = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (opened == kNoSocket)
    {
        return false;
    }

    int const reuse = 1;
    ::setsockopt(
        opened, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse)
    );

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (::bind(opened, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0)
    {
        closeSocket(opened);
        return false;
    }

    socklen_t addressLength = sizeof(addr);
    if (::getsockname(opened, reinterpret_cast<sockaddr*>(&addr), &addressLength) == 0)
    {
        port_ = ntohs(addr.sin_port);
    }
    socket_ = opened;
    return true;
}

WatchHeartRateSource::~WatchHeartRateSource()
{
    worker_.request_stop();
    if (worker_.joinable())
    {
        worker_.join();
    }

    if (socket_ != kNoSocket)
    {
        closeSocket(socket_);
    }
}

auto WatchHeartRateSource::read() const -> HeartRateResult
{
    const auto reading = latest_.get();
    return reading.status == HeartRateStatus::Valid ? reading : refused_.get();
}

void WatchHeartRateSource::setPairingCode(
    std::string_view code
)
{
    const std::scoped_lock lock(pairingMutex_);
    pairingCode_ = code;
    pairedSender_.reset();
    refusalLogged_ = false;
    refused_.clear();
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
        refused_.set({.bpm = 0, .status = HeartRateStatus::WrongPairingCode});
        if (!refusalLogged_)
        {
            logMessage(
                LogLevel::Warning,
                "Heart-rate watch refused, it sends another pairing code: ",
                describeAddress(sender)
            );
            refusalLogged_ = true;
        }
        return std::nullopt;
    }

    const auto now = LatestReading::Clock::now();
    if (pairedSender_ != sender)
    {
        if (pairedSender_ && now - pairedSenderSeen_ < kSilence)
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
    std::mutex mutex;
    std::condition_variable_any stopped;
    while (!stop.stop_requested() && socket_ == kNoSocket)
    {
        std::unique_lock lock(mutex);
        stopped.wait_for(lock, stop, kPortRetry, [] -> bool { return false; });
        if (!stop.stop_requested() && openPort(wantedPort_))
        {
            logMessage(LogLevel::Info, "Heart-rate UDP port open: ", wantedPort_);
        }
    }

    while (!stop.stop_requested())
    {
        receive();
    }
}

void WatchHeartRateSource::receive()
{
    pollfd descriptor{
        .fd = socket_,
        .events = POLLIN,
        .revents = 0,
    };
    if (pollSocket(descriptor) <= 0)
    {
        return;
    }

    std::array<char, 32> buffer{};
    sockaddr_in sender{};
    socklen_t senderLength = sizeof(sender);
    auto const size = ::recvfrom(
        socket_,
        buffer.data(),
        static_cast<BufferLength>(buffer.size()),
        0,
        reinterpret_cast<sockaddr*>(&sender),
        &senderLength
    );
    if (size <= 0)
    {
        return;
    }

    const auto bpm = accept(
        std::string_view(buffer.data(), static_cast<std::size_t>(size)), sender.sin_addr.s_addr
    );
    if (bpm)
    {
        latest_.set({.bpm = *bpm, .status = HeartRateStatus::Valid});
    }
}
