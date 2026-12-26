#ifndef UTILS_FRAMECHECKER_HPP
#define UTILS_FRAMECHECKER_HPP

#include "opencv2/core/mat.hpp"

#include <array>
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
        constexpr std::uint64_t seed = 0xCBF29CE484222325ULL;
        constexpr std::size_t laneCount = 4;
        std::array<std::uint64_t, laneCount> lanes = {seed, seed + 1, seed + 2, seed + 3};
        const auto mix = [](std::uint64_t& hash, std::uint64_t value) -> void {
            hash = (hash ^ value) * multiplier;
            hash ^= hash >> 32U;
        };

        const auto rowBytes = static_cast<std::size_t>(frame.cols) * frame.elemSize();
        for (int row = 0; row < frame.rows; ++row)
        {
            const auto* bytes = frame.ptr<std::uint8_t>(row);
            std::size_t offset = 0;
            std::array<std::uint64_t, laneCount> words{};
            for (; offset + sizeof(words) <= rowBytes; offset += sizeof(words))
            {
                std::memcpy(words.data(), bytes + offset, sizeof(words));
                for (std::size_t lane = 0; lane < laneCount; ++lane)
                {
                    mix(lanes.at(lane), words.at(lane));
                }
            }
            for (; offset < rowBytes; ++offset)
            {
                mix(lanes.front(), bytes[offset]);
            }
        }
        for (std::size_t lane = 1; lane < laneCount; ++lane)
        {
            mix(lanes.front(), lanes.at(lane));
        }
        return lanes.front();
    }

    T previousResult_{};
    std::uint64_t previousFingerprint_ = 0;
    int previousRows_ = 0;
    int previousCols_ = 0;
    int previousType_ = 0;
    bool hasPreviousFrame_ = false;
};

#endif // UTILS_FRAMECHECKER_HPP
