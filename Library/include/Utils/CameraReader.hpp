#ifndef UTILS_CAMERAREADER_HPP
#define UTILS_CAMERAREADER_HPP

#include "Utils/CameraList.hpp"
#include "opencv2/core/mat.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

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

    [[nodiscard]] virtual auto open(const CameraSettings& settings) -> bool = 0;
    /** Waits for the next frame, which retrieve() decodes. */
    [[nodiscard]] virtual auto grab() -> bool = 0;
    [[nodiscard]] virtual auto retrieve(cv::Mat& frame) -> bool = 0;
    virtual void release() = 0;
};

class CameraReader
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr int kMaxFailedReads = 10;
    static constexpr Clock::duration kDefaultRetryInterval = std::chrono::seconds(1);

    explicit CameraReader(
        CameraSettings settings,
        std::unique_ptr<CameraDevice> device = nullptr,
        Clock::duration retryInterval = kDefaultRetryInterval
    );
    ~CameraReader();

    CameraReader(const CameraReader&) = delete;
    auto operator=(const CameraReader&) -> CameraReader& = delete;
    CameraReader(CameraReader&&) = delete;
    auto operator=(CameraReader&&) -> CameraReader& = delete;

    [[nodiscard]] auto grab() -> FrameRead;
    [[nodiscard]] auto retrieve(cv::Mat& frame) -> bool;

    void select(CameraSettings settings);

    [[nodiscard]] auto settings() const -> const CameraSettings&;

private:

    [[nodiscard]] auto open() -> bool;
    void close();
    [[nodiscard]] auto name() const -> std::string;

    CameraSettings settings_;
    std::unique_ptr<CameraDevice> device_;
    Clock::duration retryInterval_;
    std::optional<Clock::time_point> lastOpenAttempt_;
    bool opened_ = false;
    bool lost_ = false;
    int failedReads_ = 0;
    int failedDecodes_ = 0;
};

#endif // UTILS_CAMERAREADER_HPP
