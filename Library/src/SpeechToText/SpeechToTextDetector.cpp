#include "SpeechToText/SpeechToTextDetector.hpp"

#include "SpeechToText/AudioCapture.hpp"
#include "SpeechToText/AudioSource.hpp"
#include "SpeechToText/SpeechRecognizer.hpp"
#include "SpeechToText/SpeechTypes.hpp"
#include "Utils/Log.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

SpeechToTextDetector::SpeechToTextDetector(
    const std::string& modelPath
)
    : SpeechToTextDetector(modelPath, std::make_unique<AudioCapture>())
{
}

SpeechToTextDetector::SpeechToTextDetector(
    const std::string& modelPath, std::unique_ptr<AudioSource> audioSource
)
    : audioSource_(std::move(audioSource))
    , recognizer_(std::make_unique<SpeechRecognizer>(modelPath))
{
    if (!audioSource_)
    {
        throw std::invalid_argument("speech-to-text audio source must not be null");
    }
}

SpeechToTextDetector::~SpeechToTextDetector()
{
    stop();
}

void SpeechToTextDetector::toggle(
    bool state
)
{
    enabled_ = state;
    if (state)
    {
        start();
        return;
    }

    stop();
}

auto SpeechToTextDetector::microphones() -> std::vector<Microphone>
{
    return whileStopped([this] -> std::vector<Microphone> { return audioSource_->microphones(); });
}

auto SpeechToTextDetector::microphonesChanged() -> bool
{
    recoverCapture();
    return std::exchange(microphonesChanged_, false);
}

void SpeechToTextDetector::recoverCapture(
    Clock::time_point now
)
{
    const bool changed = audioSource_->microphonesChanged();
    microphonesChanged_ |= changed;
    if (!enabled_)
    {
        recovering_ = false;
        return;
    }

    if (running_ && audioSource_->isCapturing())
    {
        recovering_ = false;
        if (changed && audioSource_->prefersAnotherMicrophone())
        {
            stop();
            start();
        }
        return;
    }

    if (changed || (running_ && !recovering_))
    {
        recovering_ = true;
        retryAt_ = now;
        retryWait_ = kFirstRetry;
    }
    if (!recovering_ || now < retryAt_)
    {
        return;
    }

    stop();
    start();
    retryAt_ = now + retryWait_;
    retryWait_ = std::min(retryWait_ * 2, kLastRetry);
}

auto SpeechToTextDetector::selectMicrophone(
    const std::string& id
) -> bool
{
    return whileStopped([this, &id] -> bool { return audioSource_->selectMicrophone(id); });
}

auto SpeechToTextDetector::setVocabulary(
    const std::vector<std::string>& phrases
) -> bool
{
    std::scoped_lock const lock(recognizerMutex_);
    return recognizer_->setVocabulary(phrases);
}

void SpeechToTextDetector::setEndpointer(
    const SpeechEndpointer& endpointer
)
{
    std::scoped_lock const lock(recognizerMutex_);
    endpointer_ = endpointer;
    recognizer_->setEndpointer(endpointer);
}

auto SpeechToTextDetector::knowsWord(
    const std::string& word
) const -> bool
{
    std::scoped_lock const lock(recognizerMutex_);
    return recognizer_->knowsWord(word);
}

auto SpeechToTextDetector::pollUtterance() -> std::optional<SpeechUtterance>
{
    std::scoped_lock const lock(textMutex_);
    if (utterances_.empty())
    {
        return std::nullopt;
    }

    SpeechUtterance utterance = std::move(utterances_.front());
    utterances_.pop_front();
    return utterance;
}

auto SpeechToTextDetector::setModel(
    const std::string& modelPath
) -> bool
{
    std::unique_ptr<SpeechRecognizer> recognizer;
    try
    {
        recognizer = std::make_unique<SpeechRecognizer>(modelPath);
    }
    catch (const std::runtime_error& error)
    {
        logMessage(LogLevel::Error, "Cannot load the speech model ", modelPath, ": ", error.what());
        return false;
    }

    return whileStopped([this, &recognizer] -> bool {
        std::scoped_lock const lock(recognizerMutex_);
        if (endpointer_)
        {
            recognizer->setEndpointer(*endpointer_);
        }
        recognizer_ = std::move(recognizer);
        setText({});
        std::scoped_lock const queueLock(textMutex_);
        utterances_.clear();
        lastPartial_.clear();
        return true;
    });
}

void SpeechToTextDetector::setTextLifetime(
    std::chrono::milliseconds lifetime
)
{
    std::scoped_lock const lock(textMutex_);
    textLifetime_ = lifetime;
}

auto SpeechToTextDetector::process(
    Clock::time_point now
) const -> std::string
{
    return getText(now);
}

void SpeechToTextDetector::start()
{
    if (running_.exchange(true))
    {
        return;
    }

    if (!audioSource_->start())
    {
        running_ = false;
        return;
    }

    bool rateSet = false;
    {
        std::scoped_lock const lock(recognizerMutex_);
        rateSet = recognizer_->setSampleRate(audioSource_->sampleRate());
    }

    if (!rateSet)
    {
        logMessage(
            LogLevel::Error, "Cannot recognize audio at ", audioSource_->sampleRate(), " Hz"
        );
        audioSource_->stop();
        running_ = false;
        return;
    }

    worker_ = std::thread(&SpeechToTextDetector::run, this);
}

void SpeechToTextDetector::stop()
{
    if (!running_.exchange(false))
    {
        return;
    }

    audioSource_->stop();

    if (worker_.joinable())
    {
        worker_.join();
    }
}

void SpeechToTextDetector::run()
{
    std::vector<int16_t> buffer(AudioCapture::framesPerBuffer);

    while (running_)
    {
        if (!audioSource_->read(buffer))
        {
            break;
        }

        processAudio(buffer);
    }

    RecognitionResult flushed;
    {
        std::scoped_lock const lock(recognizerMutex_);
        flushed = recognizer_->flush();
    }
    handleResult(std::move(flushed));
}

void SpeechToTextDetector::processAudio(
    const std::vector<int16_t>& buffer
)
{
    trackLevel(buffer);
    RecognitionResult result;
    {
        std::scoped_lock const lock(recognizerMutex_);
        result = recognizer_->recognize(buffer.data(), buffer.size());
    }
    handleResult(std::move(result));
}

void SpeechToTextDetector::trackLevel(
    const std::vector<int16_t>& buffer
)
{
    if (buffer.empty())
    {
        return;
    }

    double sum = 0.0;
    for (const int16_t sample : buffer)
    {
        const double value = static_cast<double>(sample) / 32768.0;
        sum += value * value;
    }

    const auto rms = static_cast<float>(std::sqrt(sum / static_cast<double>(buffer.size())));
    utterancePeak_ = std::max(utterancePeak_, rms);
    utteranceLevelSum_ += rms;
    ++utteranceBuffers_;
}

void SpeechToTextDetector::handleResult(
    RecognitionResult result
)
{
    if (!result.text.empty())
    {
        setText(result.text);
    }

    const bool partialChanged =
        !result.isFinal && !result.text.empty() && result.text != lastPartial_;
    const bool utteranceEnded =
        result.isFinal && (!result.text.empty() || !result.words.empty() || !lastPartial_.empty());
    if (!partialChanged && !utteranceEnded)
    {
        if (result.isFinal)
        {
            utterancePeak_ = 0.0F;
            utteranceLevelSum_ = 0.0;
            utteranceBuffers_ = 0;
        }
        return;
    }

    SpeechUtterance utterance{
        .id = utteranceId_,
        .isFinal = result.isFinal,
        .text = std::move(result.text),
        .words = std::move(result.words),
        .peakLevel = utterancePeak_,
        .meanLevel =
            utteranceBuffers_ == 0
                ? 0.0F
                : static_cast<float>(utteranceLevelSum_ / static_cast<double>(utteranceBuffers_)),
        .timestampMilliseconds =
            std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch())
                .count(),
    };

    if (result.isFinal)
    {
        ++utteranceId_;
        lastPartial_.clear();
        utterancePeak_ = 0.0F;
        utteranceLevelSum_ = 0.0;
        utteranceBuffers_ = 0;
    }
    else
    {
        lastPartial_ = utterance.text;
    }

    std::scoped_lock const lock(textMutex_);
    utterances_.push_back(std::move(utterance));
    while (utterances_.size() > kMaxQueuedUtterances)
    {
        utterances_.pop_front();
    }
}

void SpeechToTextDetector::setText(
    std::string text
)
{
    std::scoped_lock const lock(textMutex_);
    currentText_ = std::move(text);
    textUpdatedAt_ = Clock::now();
}

auto SpeechToTextDetector::getText(
    Clock::time_point now
) const -> std::string
{
    std::scoped_lock const lock(textMutex_);
    if (now - textUpdatedAt_ > textLifetime_)
    {
        return {};
    }
    return currentText_;
}
