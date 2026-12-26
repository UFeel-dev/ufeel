#include "ufeel/Pipeline/Session.hpp"

#include "ufeel/Model/BodyTrackingResult.hpp"
#include "ufeel/Model/Camera.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/EyeTrackingResult.hpp"
#include "ufeel/Model/FaceRecognitionResult.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/Frame.hpp"
#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Model/HandTrackingResult.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/Microphone.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"
#include "ufeel/Model/Status.hpp"
#include "ufeel/Native/Error.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Pipeline/Clock.hpp"
#include "ufeel/Pipeline/FeatureDemand.hpp"
#include "ufeel/Pipeline/FeatureScheduler.hpp"
#include "ufeel/Pipeline/Snapshot.hpp"

#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace ufeel
{

namespace
{

constexpr std::string_view frameUnavailableMessage = "Camera frame unavailable";
constexpr std::string_view cameraUnavailableMessage = "Camera unavailable, reconnecting";
constexpr auto idleWait = std::chrono::milliseconds(20);
constexpr auto frameRetryWait = std::chrono::milliseconds(50);
constexpr auto errorRetryWait = std::chrono::milliseconds(500);
constexpr auto microphoneCheckInterval = std::chrono::seconds(1);

} // namespace

Session::Session(
    Processor processor, SessionOptions options
)
    : processor_(std::move(processor))
    , options_(std::move(options))
    , demand_(options_.demandTimeout)
    , scheduler_(options_.intervals)
{
    const DetectionType supported = processor_.supportedFeatures();
    supported_.store(supported);
    for (const DetectionType feature : singleDetectionTypes)
    {
        if (!hasAny(supported, feature))
        {
            markUnsupported(feature);
        }
    }
    latest_ = snapshot(0, {});
}

Session::~Session() = default;

void Session::start()
{
    if (thread_.joinable())
    {
        throw std::logic_error("The UFeel session is already started.");
    }

    thread_ = std::jthread([this](const std::stop_token& stop) -> void { run(stop); });
}

auto Session::demand() -> FeatureDemand&
{
    return demand_;
}

auto Session::scheduler() -> FeatureScheduler&
{
    return scheduler_;
}

auto Session::latest() const -> std::shared_ptr<const Snapshot>
{
    const std::scoped_lock lock(latestMutex_);
    return latest_;
}

auto Session::supportedFeatures() const -> DetectionType
{
    return supported_.load();
}

auto Session::isSpeechToTextEnabled() const -> bool
{
    return speechEnabled_.load();
}

auto Session::selectedMicrophoneId() const -> std::string
{
    const std::scoped_lock lock(microphoneMutex_);
    return selectedMicrophoneId_;
}

auto Session::setSpeechToTextEnabled(
    bool enabled
) -> std::future<void>
{
    return execute([this, enabled](Processor& processor) -> void {
        processor.setSpeechToTextEnabled(enabled);
        if (!hasAny(supported_.load(), DetectionType::SpeechToText) ||
            speechEnabled_.exchange(enabled) == enabled)
        {
            return;
        }

        if (enabled)
        {
            demand_.pin(DetectionType::SpeechToText);
            return;
        }

        demand_.unpin(DetectionType::SpeechToText);
        speechToText_ = {};
        publish(latest()->message);
    });
}

auto Session::setSpeechModel(
    std::filesystem::path modelPath
) -> std::future<bool>
{
    return execute([this, modelPath = std::move(modelPath)](Processor& processor) -> bool {
        if (!processor.setSpeechModel(modelPath))
        {
            return false;
        }
        speechToText_ = speechEnabled_.load()
                            ? SpeechToTextResult{.status = SpeechToTextStatus::NoSpeech, .text = {}}
                            : SpeechToTextResult{};
        publish(latest()->message);
        return true;
    });
}

auto Session::cameras() -> std::future<std::vector<Camera>>
{
    return execute([](Processor& processor) -> std::vector<Camera> { return processor.cameras(); });
}

auto Session::selectCamera(
    CameraSelection selection
) -> std::future<bool>
{
    return execute([this, selection = std::move(selection)](Processor& processor) -> bool {
        if (!processor.selectCamera(selection))
        {
            return false;
        }
        capture_.reset();
        return true;
    });
}

auto Session::microphones() -> std::future<std::vector<Microphone>>
{
    return execute([](Processor& processor) -> std::vector<Microphone> {
        return processor.microphones();
    });
}

auto Session::selectMicrophone(
    std::string id
) -> std::future<bool>
{
    return execute([this, id = std::move(id)](Processor& processor) -> bool {
        if (!processor.selectMicrophone(id))
        {
            return false;
        }

        const std::scoped_lock lock(microphoneMutex_);
        selectedMicrophoneId_ = id;
        return true;
    });
}

void Session::enqueue(
    Command command
)
{
    {
        const std::scoped_lock lock(commandsMutex_);
        commands_.push_back(std::move(command));
    }
    commandsAvailable_.notify_one();
}

void Session::run(
    const std::stop_token& stop
)
{
    while (!stop.stop_requested())
    {
        try
        {
            runCommands(stop);
            checkMicrophones();
            step(stop);
        }
        catch (const std::exception& error)
        {
            publishFailure(error.what());
            waitForCommands(stop, errorRetryWait);
        }
        catch (...)
        {
            publishFailure("Unknown error");
            waitForCommands(stop, errorRetryWait);
        }
    }
}

void Session::runCommands(
    const std::stop_token& stop
)
{
    while (!stop.stop_requested())
    {
        Command command;
        {
            const std::scoped_lock lock(commandsMutex_);
            if (commands_.empty())
            {
                return;
            }
            command = std::move(commands_.front());
            commands_.pop_front();
        }
        command(processor_);
    }
}

void Session::waitForCommands(
    const std::stop_token& stop, Clock::duration timeout
)
{
    std::unique_lock lock(commandsMutex_);
    commandsAvailable_.wait_for(lock, stop, timeout, [this]() -> bool {
        return !commands_.empty();
    });
}

void Session::checkMicrophones()
{
    if (!options_.onMicrophonesChanged)
    {
        return;
    }

    const auto now = Clock::now();
    if (lastMicrophoneCheck_ && now - *lastMicrophoneCheck_ < microphoneCheckInterval)
    {
        return;
    }

    lastMicrophoneCheck_ = now;
    if (processor_.haveMicrophonesChanged())
    {
        options_.onMicrophonesChanged();
    }
}

void Session::step(
    const std::stop_token& stop
)
{
    const DetectionType active = demand_.active(Clock::now()) & supportedFeatures();
    const bool activeChanged = active != lastActive_;
    if (activeChanged)
    {
        resetInactive(active);
        lastActive_ = active;
    }

    const bool needsFrames =
        hasAny(active, imageDetectionTypes) || options_.onFrameCaptured != nullptr;
    if (!needsFrames)
    {
        capture_.reset();
    }

    const bool wasAvailable = frameAvailable_;
    const Status previousFrameStatus = frameStatus_;
    frameAvailable_ = needsFrames && captureFrame(stop);
    if (!needsFrames)
    {
        frameStatus_ = Status::InvalidFrame;
    }

    const DetectionType due =
        scheduler_.takeDue(Clock::now(), frameAvailable_ ? active : active & ~imageDetectionTypes);
    if (due != DetectionType::None)
    {
        const Status status = process(due);
        publish(
            status == Status::Ok || status == Status::UnsupportedFeature
                ? frameMessage(needsFrames)
                : "Detection failed (" + std::string(toString(status)) +
                      "), retrying on the next frame"
        );
        return;
    }

    if (needsFrames && !frameAvailable_)
    {
        if (wasAvailable || activeChanged || sequence_ == 0 || frameStatus_ != previousFrameStatus)
        {
            publish(frameMessage(needsFrames));
        }
        waitForCommands(stop, frameRetryWait);
        return;
    }

    if (activeChanged)
    {
        publish(frameMessage(needsFrames));
    }

    if (!needsFrames)
    {
        waitForCommands(stop, idleWait);
    }
}

void Session::submitFrame(
    Frame frame
)
{
    {
        const std::scoped_lock lock(submittedMutex_);
        submitted_ = SubmittedFrame{.frame = std::move(frame), .submittedAt = Clock::now()};
    }
    frameSubmitted_.notify_all();
}

auto Session::takeSubmittedFrame() -> std::optional<SubmittedFrame>
{
    const std::scoped_lock lock(submittedMutex_);
    return std::exchange(submitted_, std::nullopt);
}

auto Session::captureExternalFrame(
    const std::stop_token& stop
) -> Status
{
    auto submitted = takeSubmittedFrame();
    if (!submitted && externalFrameSet_)
    {
        std::unique_lock lock(submittedMutex_);
        frameSubmitted_.wait_for(lock, stop, frameRetryWait, [this]() -> bool {
            return submitted_.has_value();
        });
        submitted = std::exchange(submitted_, std::nullopt);
    }

    if (!submitted)
    {
        return externalFrameSet_ ? Status::Ok : Status::InvalidFrame;
    }

    const Status status = processor_.setFrame(submitted->frame);
    if (status == Status::Ok)
    {
        externalFrameSet_ = true;
        frameCapturedAt_ = submitted->submittedAt;
    }
    return status;
}

auto Session::captureFrame(
    const std::stop_token& stop
) -> bool
{
    const bool external = processor_.frameSource() == FrameSourceKind::External;
    const Status status = external ? captureExternalFrame(stop) : capture_.capture(processor_);
    if (status == Status::Ok)
    {
        frameStatus_ = Status::Ok;
        if (!external)
        {
            frameCapturedAt_ = Clock::now();
        }
        if (options_.onFrameCaptured)
        {
            options_.onFrameCaptured(processor_);
        }
        return true;
    }

    if (status != Status::InvalidFrame && status != Status::CameraUnavailable)
    {
        throw Error(status, "capture a camera frame");
    }

    frameStatus_ = status;
    emotions_ = {.status = EmotionStatus::FrameUnavailable, .scores = {}};
    eyeTracking_ = {.status = EyeTrackingStatus::FrameUnavailable};
    handTracking_ = {.status = HandTrackingStatus::FrameUnavailable, .hands = {}};
    bodyTracking_ = {.status = BodyTrackingStatus::FrameUnavailable, .body = {}};
    faceRecognition_ = {.status = FaceRecognitionStatus::FrameUnavailable};
    resetTiming(imageDetectionTypes);
    smoother_.reset();
    return false;
}

auto Session::process(
    DetectionType due
) -> Status
{
    Status result = Status::Ok;
    for (const DetectionType feature : singleDetectionTypes)
    {
        if (!hasAny(due, feature))
        {
            continue;
        }

        const auto start = Clock::now();
        const Status status = processor_.updateFromCurrentFrame(feature);
        if (status != Status::Ok)
        {
            result = result == Status::Ok ? status : result;
            continue;
        }

        timings_.at(detectionIndex(feature)) = {
            .capturedAt = hasAny(imageDetectionTypes, feature) ? frameCapturedAt_ : start,
            .processingTime = Clock::now() - start,
        };
        readResults(feature);
    }
    return result;
}

void Session::resetTiming(
    DetectionType features
)
{
    for (const DetectionType feature : singleDetectionTypes)
    {
        if (hasAny(features, feature))
        {
            timings_.at(detectionIndex(feature)) = {};
        }
    }
}

void Session::readResults(
    DetectionType features
)
{
    if (hasAny(features, DetectionType::Emotions))
    {
        emotions_ = processor_.emotions();
    }

    if (hasAny(features, DetectionType::EyeTracking))
    {
        eyeTracking_ = smoother_.smooth(processor_.eyeTracking());
    }

    if (hasAny(features, DetectionType::SpeechToText))
    {
        speechToText_ = speechEnabled_.load() ? processor_.speechToText() : SpeechToTextResult{};
    }

    if (hasAny(features, DetectionType::HeartRate))
    {
        heartRate_ = processor_.heartRate();
    }

    if (hasAny(features, DetectionType::HandTracking))
    {
        handTracking_ = processor_.handTracking();
    }
    if (hasAny(features, DetectionType::BodyTracking))
    {
        bodyTracking_ = processor_.bodyTracking();
    }
    if (hasAny(features, DetectionType::FaceRecognition))
    {
        faceRecognition_ = processor_.faceRecognition();
    }
}

void Session::resetInactive(
    DetectionType active
)
{
    active = active | ~supportedFeatures();
    resetTiming(~active);
    if (!hasAny(active, DetectionType::Emotions))
    {
        emotions_ = {};
    }

    if (!hasAny(active, DetectionType::EyeTracking))
    {
        eyeTracking_ = {};
        smoother_.reset();
    }

    if (!hasAny(active, DetectionType::HeartRate))
    {
        heartRate_ = {};
    }

    if (!hasAny(active, DetectionType::HandTracking))
    {
        handTracking_ = {};
    }
    if (!hasAny(active, DetectionType::BodyTracking))
    {
        bodyTracking_ = {};
    }
    if (!hasAny(active, DetectionType::FaceRecognition))
    {
        faceRecognition_ = {};
    }
}

void Session::markUnsupported(
    DetectionType feature
)
{
    supported_.store(supported_.load() & ~feature);

    switch (feature)
    {
    case DetectionType::Emotions:
        emotions_ = {.status = EmotionStatus::UnsupportedFeature};
        break;
    case DetectionType::EyeTracking:
        eyeTracking_ = {.status = EyeTrackingStatus::UnsupportedFeature};
        break;
    case DetectionType::SpeechToText:
        speechToText_ = {.status = SpeechToTextStatus::UnsupportedFeature, .text = {}};
        break;
    case DetectionType::HeartRate:
        heartRate_ = {.status = HeartRateStatus::UnsupportedFeature};
        break;
    case DetectionType::HandTracking:
        handTracking_ = {.status = HandTrackingStatus::UnsupportedFeature, .hands = {}};
        break;
    case DetectionType::BodyTracking:
        bodyTracking_ = {.status = BodyTrackingStatus::UnsupportedFeature, .body = {}};
        break;
    case DetectionType::FaceRecognition:
        faceRecognition_ = {.status = FaceRecognitionStatus::UnsupportedFeature};
        break;
    case DetectionType::None:
        break;
    }
}

auto Session::frameMessage(
    bool needsFrames
) const -> std::string
{
    if (!needsFrames || frameAvailable_)
    {
        return {};
    }
    return std::string(
        frameStatus_ == Status::CameraUnavailable ? cameraUnavailableMessage
                                                  : frameUnavailableMessage
    );
}

void Session::publish(
    std::string message
)
{
    const auto snapshot = store(std::move(message));
    if (options_.onSnapshot)
    {
        options_.onSnapshot(snapshot);
    }
}

void Session::publishFailure(
    const std::string& message
)
{
    try
    {
        publish(message);
    }
    catch (const std::exception& error)
    {
        store(message + ". Snapshot handler failed: " + error.what());
    }
    catch (...)
    {
        store(message + ". Snapshot handler failed");
    }
}

auto Session::store(
    std::string message
) -> std::shared_ptr<const Snapshot>
{
    auto stored = snapshot(++sequence_, std::move(message));

    {
        const std::scoped_lock lock(latestMutex_);
        latest_ = stored;
    }
    return stored;
}

auto Session::snapshot(
    std::uint64_t sequence, std::string message
) const -> std::shared_ptr<const Snapshot>
{
    return std::make_shared<const Snapshot>(Snapshot{
        .sequence = sequence,
        .frameAvailable = frameAvailable_,
        .frameStatus = frameStatus_,
        .message = std::move(message),
        .emotions = emotions_,
        .eyeTracking = eyeTracking_,
        .speechToText = speechToText_,
        .heartRate = heartRate_,
        .handTracking = handTracking_,
        .bodyTracking = bodyTracking_,
        .faceRecognition = faceRecognition_,
        .emotionsTiming = timings_.at(detectionIndex(DetectionType::Emotions)),
        .eyeTrackingTiming = timings_.at(detectionIndex(DetectionType::EyeTracking)),
        .speechToTextTiming = timings_.at(detectionIndex(DetectionType::SpeechToText)),
        .heartRateTiming = timings_.at(detectionIndex(DetectionType::HeartRate)),
        .handTrackingTiming = timings_.at(detectionIndex(DetectionType::HandTracking)),
        .bodyTrackingTiming = timings_.at(detectionIndex(DetectionType::BodyTracking)),
        .faceRecognitionTiming = timings_.at(detectionIndex(DetectionType::FaceRecognition)),
    });
}

} // namespace ufeel
