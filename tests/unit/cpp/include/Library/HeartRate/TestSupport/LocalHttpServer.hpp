#ifndef LIBRARY_HEARTRATE_TESTSUPPORT_LOCALHTTPSERVER_HPP
#define LIBRARY_HEARTRATE_TESTSUPPORT_LOCALHTTPSERVER_HPP

#include "Library/HeartRate/TestSupport/TestSocket.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <asm-generic/socket.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#endif

class LocalHttpServer
{
public:

    LocalHttpServer(LocalHttpServer&&) = delete;
    auto operator=(LocalHttpServer&&) -> LocalHttpServer& = delete;
    LocalHttpServer(
        int statusCode, std::string body, std::string headers = ""
    )
        : statusCode_(statusCode)
        , body_(std::move(body))
        , headers_(std::move(headers))
    {
        socket_ = openTestSocket(SOCK_STREAM);
        if (socket_ == kNoTestSocket)
        {
            return;
        }

        const int reuseAddress = 1;
        static_cast<void>(::setsockopt(
            socket_,
            SOL_SOCKET,
            SO_REUSEADDR,
            reinterpret_cast<const char*>(&reuseAddress),
            sizeof(reuseAddress)
        ));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;

        if (::bind(socket_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
            ::listen(socket_, 8) < 0)
        {
            closeSocket();
            return;
        }

        TestSocketLength addressLength = sizeof(address);
        if (::getsockname(socket_, reinterpret_cast<sockaddr*>(&address), &addressLength) < 0)
        {
            closeSocket();
            return;
        }

        port_ = ntohs(address.sin_port);
        worker_ = std::thread([this] -> void { serve(); });
    }

    ~LocalHttpServer()
    {
        running_ = false;
        if (socket_ != kNoTestSocket)
        {
            static_cast<void>(::shutdown(socket_, kShutdownBoth));
        }
        if (worker_.joinable())
        {
            worker_.join();
        }
        closeSocket();
    }

    LocalHttpServer(const LocalHttpServer&) = delete;
    auto operator=(const LocalHttpServer&) -> LocalHttpServer& = delete;

    [[nodiscard]] auto isReady() const -> bool
    {
        return socket_ != kNoTestSocket && port_ != 0;
    }

    [[nodiscard]] auto waitForRequests(
        int count
    ) const -> bool
    {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (requestCount_ < count && std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return requestCount_ >= count;
    }

    [[nodiscard]] auto url() const -> std::string
    {
        return "http://127.0.0.1:" + std::to_string(port_);
    }

private:

    void serve()
    {
        while (running_)
        {
            pollfd descriptor{
                .fd = socket_,
                .events = POLLIN,
                .revents = 0,
            };

            if (pollTestSocket(descriptor, 50) <= 0 || !running_)
            {
                continue;
            }

            const TestSocket client = ::accept(socket_, nullptr, nullptr);
            if (client == kNoTestSocket)
            {
                continue;
            }

            ++requestCount_;
            std::array<char, 4096> request{};
            static_cast<void>(
                ::recv(client, request.data(), static_cast<TestBufferLength>(request.size()), 0)
            );

            const std::string response = "HTTP/1.1 " + std::to_string(statusCode_) +
                                         " Test\r\n"
                                         "Content-Type: application/json\r\n"
                                         "Content-Length: " +
                                         std::to_string(body_.size()) + "\r\n" + headers_ +
                                         "Connection: close\r\n\r\n" + body_;

            std::size_t sent = 0;
            while (sent < response.size())
            {
                const auto count = ::send(
                    client,
                    response.data() + sent,
                    static_cast<TestBufferLength>(response.size() - sent),
                    kSendFlags
                );
                if (count <= 0)
                {
                    break;
                }
                sent += static_cast<std::size_t>(count);
            }

            closeTestSocket(client);
        }
    }

    void closeSocket()
    {
        if (socket_ != kNoTestSocket)
        {
            closeTestSocket(socket_);
            socket_ = kNoTestSocket;
        }
    }

    int statusCode_{};
    std::string body_;
    std::string headers_;
    TestSocket socket_{kNoTestSocket};
    std::uint16_t port_{};
    std::atomic<bool> running_{true};
    std::atomic<int> requestCount_{0};
    std::thread worker_;
};

#endif // LIBRARY_HEARTRATE_TESTSUPPORT_LOCALHTTPSERVER_HPP
