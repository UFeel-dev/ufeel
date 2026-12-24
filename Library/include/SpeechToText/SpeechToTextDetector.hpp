#ifndef SPEECHTOTEXT_SPEECHTOTEXTDETECTOR_HPP
#define SPEECHTOTEXT_SPEECHTOTEXTDETECTOR_HPP

#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechRecognizer.hpp"
#include "SpeechToText/SpeechTypes.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

class SpeechToTextDetector
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::milliseconds kDefaultTextLifetime{3000};
    static constexpr std::size_t kMaxQueuedUtterances = 32;
    static constexpr std::chrono::seconds kFirstRetry{1};
    static constexpr std::chrono::seconds kLastRetry{30};

    explicit SpeechToTextDetector(const std::string& modelPath);
    SpeechToTextDetector(const std::string& modelPath, std::unique_ptr<AudioSource> audioSource);

    ~SpeechToTextDetector();

    SpeechToTextDetector(const SpeechToTextDetector&) = delete;
    auto operator=(const SpeechToTextDetector&) -> SpeechToTextDetector& = delete;

    SpeechToTextDetector(SpeechToTextDetector&&) = delete;
    auto operator=(SpeechToTextDetector&&) -> SpeechToTextDetector& = delete;

    void toggle(bool state);

    /** Both restart a running capture, so the devices can be rescanned. */
    [[nodiscard]] auto microphones() -> std::vector<Microphone>;
    auto selectMicrophone(const std::string& id) -> bool;
    [[nodiscard]] auto microphonesChanged() -> bool;
    void recoverCapture(Clock::time_point now = Clock::now());

    /** False, keeping the previous vocabulary, when no phrase can be recognized. */
    [[nodiscard]] auto setVocabulary(const std::vector<std::string>& phrases) -> bool;
    void setEndpointer(const SpeechEndpointer& endpointer);
    [[nodiscard]] auto knowsWord(const std::string& word) const -> bool;
    /** Oldest queued utterance event first. The queue keeps the latest kMaxQueuedUtterances. */
    [[nodiscard]] auto pollUtterance() -> std::optional<SpeechUtterance>;
    /** False, keeping the current model, when it cannot be loaded. Clears the vocabulary and the
     * text. */
    [[nodiscard]] auto setModel(const std::string& modelPath) -> bool;
    void setTextLifetime(std::chrono::milliseconds lifetime);

    [[nodiscard]]
    auto process(Clock::time_point now = Clock::now()) const -> std::string;

private:

    std::unique_ptr<AudioSource> audioSource_;
    mutable std::mutex recognizerMutex_;
    std::unique_ptr<SpeechRecognizer> recognizer_;
    std::optional<SpeechEndpointer> endpointer_;

    std::thread worker_;
    std::atomic<bool> running_{false};
    bool enabled_ = false;
    bool microphonesChanged_ = false;
    bool recovering_ = false;
    Clock::time_point retryAt_;
    std::chrono::seconds retryWait_ = kFirstRetry;

    mutable std::mutex textMutex_;
    std::string currentText_;
    Clock::time_point textUpdatedAt_;
    std::chrono::milliseconds textLifetime_ = kDefaultTextLifetime;
    std::deque<SpeechUtterance> utterances_;
    std::int64_t utteranceId_ = 1;
    std::string lastPartial_;
    float utterancePeak_ = 0.0F;
    double utteranceLevelSum_ = 0.0;
    std::size_t utteranceBuffers_ = 0;

    void start();
    void stop();
    void run();

    void processAudio(const std::vector<int16_t>& buffer);
    void handleResult(RecognitionResult result);
    void trackLevel(const std::vector<int16_t>& buffer);

    template <typename Function>
    auto whileStopped(
        Function function
    ) -> decltype(function())
    {
        stop();

        auto result = function();

        if (enabled_)
        {
            start();
        }

        return result;
    }

    void setText(std::string text);

    [[nodiscard]]
    auto getText(Clock::time_point now) const -> std::string;
};

#endif // SPEECHTOTEXT_SPEECHTOTEXTDETECTOR_HPP
