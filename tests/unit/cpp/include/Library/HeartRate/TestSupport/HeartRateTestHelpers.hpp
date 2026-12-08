#ifndef LIBRARY_HEARTRATE_TESTSUPPORT_HEARTRATETESTHELPERS_HPP
#define LIBRARY_HEARTRATE_TESTSUPPORT_HEARTRATETESTHELPERS_HPP

#include "HeartRate/HeartRateDetector.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "Library/HeartRate/TestSupport/TestSocket.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

inline auto waitForHeartRate(
    const HeartRateSource& source, HeartRateStatus status, std::uint32_t bpm = 0
) -> HeartRateResult
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);

    while (std::chrono::steady_clock::now() < deadline)
    {
        const auto result = source.read();
        if (result.status == status && result.bpm == bpm)
        {
            return result;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    return source.read();
}

inline auto waitForHeartRate(
    const HeartRateSensorDetector& detector, std::uint32_t bpm
) -> HeartRateResult
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);

    while (std::chrono::steady_clock::now() < deadline)
    {
        const auto result = detector.process();
        if (result.status == HeartRateStatus::Valid && result.bpm == bpm)
        {
            return result;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    return detector.process();
}

inline auto reserveUdpPort() -> std::uint16_t
{
    const TestSocket socket = openTestSocket(SOCK_DGRAM);
    if (socket == kNoTestSocket)
    {
        return 0;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;

    if (::bind(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0)
    {
        closeTestSocket(socket);
        return 0;
    }

    TestSocketLength addressLength = sizeof(address);
    if (::getsockname(socket, reinterpret_cast<sockaddr*>(&address), &addressLength) < 0)
    {
        closeTestSocket(socket);
        return 0;
    }

    const auto port = ntohs(address.sin_port);
    closeTestSocket(socket);
    return port;
}

inline auto sendHeartRatePacket(
    std::uint16_t port, const char* data, std::size_t size, std::uint32_t sourceAddress = INADDR_ANY
) -> bool
{
    const TestSocket socket = openTestSocket(SOCK_DGRAM);
    if (socket == kNoTestSocket)
    {
        return false;
    }

    sockaddr_in source{};
    source.sin_family = AF_INET;
    source.sin_addr.s_addr = htonl(sourceAddress);
    if (::bind(socket, reinterpret_cast<sockaddr*>(&source), sizeof(source)) < 0)
    {
        closeTestSocket(socket);
        return false;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);

    const auto sent = ::sendto(
        socket,
        data,
        static_cast<TestBufferLength>(size),
        0,
        reinterpret_cast<sockaddr*>(&address),
        sizeof(address)
    );
    closeTestSocket(socket);
    return std::cmp_equal(sent, size);
}

#endif // LIBRARY_HEARTRATE_TESTSUPPORT_HEARTRATETESTHELPERS_HPP
