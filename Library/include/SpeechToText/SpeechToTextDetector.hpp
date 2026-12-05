#ifndef SPEECHTOTEXT_SPEECHTOTEXTDETECTOR_HPP
#define SPEECHTOTEXT_SPEECHTOTEXTDETECTOR_HPP

#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechRecognizer.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class SpeechToTextDetector
{
public:

    using Clock = std::chrono::steady_clock;

    static constexpr std::chrono::milliseconds kDefaultTextLifetime{3000};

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

    /** Restarts a running capture. False, keeping the previous vocabulary, when no phrase can be
     * recognized. */
    [[nodiscard]] auto setVocabulary(const std::vector<std::string>& phrases) -> bool;
    /** False, keeping the current model, when it cannot be loaded. Clears the vocabulary and the
     * text. */
    [[nodiscard]] auto setModel(const std::string& modelPath) -> bool;
    void setTextLifetime(std::chrono::milliseconds lifetime);

    [[nodiscard]]
    auto process(Clock::time_point now = Clock::now()) const -> std::string;

private:

    std::unique_ptr<AudioSource> audioSource_;
    std::unique_ptr<SpeechRecognizer> recognizer_;

    std::thread worker_;
    std::atomic<bool> running_{false};

    mutable std::mutex textMutex_;
    std::string currentText_;
    Clock::time_point textUpdatedAt_;
    std::chrono::milliseconds textLifetime_ = kDefaultTextLifetime;

    void start();
    void stop();
    void run();

    void processAudio(const std::vector<int16_t>& buffer);

    template <typename Function>
    auto whileStopped(
        Function function
    ) -> decltype(function())
    {
        const bool restart = running_;

        if (restart)
        {
            stop();
        }

        auto result = function();

        if (restart)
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
