#ifndef LIBRARY_HEARTRATE_TESTSUPPORT_TESTSOCKET_HPP
#define LIBRARY_HEARTRATE_TESTSUPPORT_TESTSOCKET_HPP

#include <cstddef>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <poll.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#ifdef _WIN32
using TestSocket = SOCKET;
using TestSocketLength = int;
using TestBufferLength = int;
inline constexpr TestSocket kNoTestSocket = INVALID_SOCKET;
inline constexpr int kShutdownBoth = SD_BOTH;
inline constexpr int kSendFlags = 0;
#else
using TestSocket = int;
using TestSocketLength = socklen_t;
using TestBufferLength = std::size_t;
inline constexpr TestSocket kNoTestSocket = -1;
inline constexpr int kShutdownBoth = SHUT_RDWR;
inline constexpr int kSendFlags = MSG_NOSIGNAL;
#endif

inline auto openTestSocket(
    int type
) -> TestSocket
{
#ifdef _WIN32
    static const bool started = [] -> bool {
        WSADATA data{};
        return ::WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    if (!started)
    {
        return kNoTestSocket;
    }
#endif
    return ::socket(AF_INET, type, 0);
}

inline void closeTestSocket(
    TestSocket socket
)
{
#ifdef _WIN32
    static_cast<void>(::closesocket(socket));
#else
    static_cast<void>(::close(socket));
#endif
}

inline auto pollTestSocket(
    pollfd& descriptor, int timeoutMs
) -> int
{
#ifdef _WIN32
    return ::WSAPoll(&descriptor, 1, timeoutMs);
#else
    return ::poll(&descriptor, 1, timeoutMs);
#endif
}

#endif // LIBRARY_HEARTRATE_TESTSUPPORT_TESTSOCKET_HPP
