#ifndef UTILS_CAMERAREADER_HPP
#define UTILS_CAMERAREADER_HPP

#include "opencv2/core/mat.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>

enum class FrameRead : std::uint8_t
{
    Frame,
    NoFrame,
    CameraUnavailable,
};

class CameraDevice
{
public:

    CameraDevice() = default;
    virtual ~CameraDevice() = default;
    CameraDevice(const CameraDevice&) = delete;
    auto operator=(const CameraDevice&) -> CameraDevice& = delete;
    CameraDevice(CameraDevice&&) = delete;
    auto operator=(CameraDevice&&) -> CameraDevice& = delete;

    [[nodiscard]] virtual auto open(int index) -> bool = 0;
    [[nodiscard]] virtual auto read(cv::Mat& frame) -> bool = 0;
    virtual void release() = 0;
};

class CameraReader
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr int kMaxFailedReads = 10;
    static constexpr Clock::duration kDefaultRetryInterval = std::chrono::seconds(1);

    explicit CameraReader(
        int index,
        std::unique_ptr<CameraDevice> device = nullptr,
        Clock::duration retryInterval = kDefaultRetryInterval
    );
    ~CameraReader();

    CameraReader(const CameraReader&) = delete;
    auto operator=(const CameraReader&) -> CameraReader& = delete;
    CameraReader(CameraReader&&) = delete;
    auto operator=(CameraReader&&) -> CameraReader& = delete;

    [[nodiscard]] auto read(cv::Mat& frame) -> FrameRead;

private:

    [[nodiscard]] auto open() -> bool;
    void close();

    int index_;
    std::unique_ptr<CameraDevice> device_;
    Clock::duration retryInterval_;
    std::optional<Clock::time_point> lastOpenAttempt_;
    bool opened_ = false;
    bool lost_ = false;
    int failedReads_ = 0;
};

#endif // UTILS_CAMERAREADER_HPP
