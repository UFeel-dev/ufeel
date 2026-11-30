#ifndef UTILS_FRAMECHECKER_HPP
#define UTILS_FRAMECHECKER_HPP

#include "opencv2/core/mat.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

template <typename T> class FrameChecker
{
public:

    FrameChecker() = default;
    FrameChecker(const FrameChecker&) = delete;
    FrameChecker(FrameChecker&&) = delete;
    auto operator=(const FrameChecker&) -> FrameChecker& = delete;
    auto operator=(FrameChecker&&) -> FrameChecker& = delete;
    ~FrameChecker() = default;

    [[nodiscard]] auto isFrameIdentical(
        const cv::Mat& frame
    ) const -> bool
    {
        if (!hasPreviousFrame_ || frame.empty())
        {
            return false;
        }

        return frame.rows == previousRows_ && frame.cols == previousCols_ &&
               frame.type() == previousType_ && fingerprint(frame) == previousFingerprint_;
    }

    auto setFrame(
        const cv::Mat& frame
    ) -> void
    {
        hasPreviousFrame_ = !frame.empty();
        if (!hasPreviousFrame_)
        {
            return;
        }

        previousRows_ = frame.rows;
        previousCols_ = frame.cols;
        previousType_ = frame.type();
        previousFingerprint_ = fingerprint(frame);
    }

    auto setResult(
        const T& result
    ) -> void
    {
        previousResult_ = result;
    }

    [[nodiscard]] auto getResult() const -> const T&
    {
        return previousResult_;
    }

    [[nodiscard]] auto hasPreviousFrame() const -> bool
    {
        return hasPreviousFrame_;
    }

private:

    [[nodiscard]] static auto fingerprint(
        const cv::Mat& frame
    ) -> std::uint64_t
    {
        constexpr std::uint64_t multiplier = 0x9E3779B97F4A7C15ULL;
        std::uint64_t hash = 0xCBF29CE484222325ULL;
        const auto mix = [&hash](std::uint64_t value) -> void {
            hash = (hash ^ value) * multiplier;
            hash ^= hash >> 32U;
        };

        const auto rowBytes = static_cast<std::size_t>(frame.cols) * frame.elemSize();
        for (int row = 0; row < frame.rows; ++row)
        {
            const auto* bytes = frame.ptr<std::uint8_t>(row);
            std::size_t offset = 0;
            for (; offset + sizeof(std::uint64_t) <= rowBytes; offset += sizeof(std::uint64_t))
            {
                std::uint64_t word = 0;
                std::memcpy(&word, bytes + offset, sizeof(word));
                mix(word);
            }
            for (; offset < rowBytes; ++offset)
            {
                mix(bytes[offset]);
            }
        }
        return hash;
    }

    T previousResult_{};
    std::uint64_t previousFingerprint_ = 0;
    int previousRows_ = 0;
    int previousCols_ = 0;
    int previousType_ = 0;
    bool hasPreviousFrame_ = false;
};

#endif // UTILS_FRAMECHECKER_HPP
