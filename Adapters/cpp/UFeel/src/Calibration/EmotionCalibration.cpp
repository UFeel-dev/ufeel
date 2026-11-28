#include "ufeel/Calibration/EmotionCalibration.hpp"

#include "ufeel/Calibration/EmotionCalibrationPresenter.hpp"
#include "ufeel/Calibration/EmotionCalibrationResult.hpp"
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Pipeline/Clock.hpp"
#include "ufeel/Pipeline/Session.hpp"
#include "ufeel/Text/Text.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <future>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace ufeel
{

namespace
{

constexpr float hardestEmotionAccuracy = 0.5F;

template <typename Result>
auto isReady(
    const std::future<Result>& future
) -> bool
{
    return future.valid() && future.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
}

auto position(
    std::size_t index
) -> std::string
{
    return std::to_string(index + 1) + "/" + std::to_string(EmotionCalibration::emotions.size());
}

auto hardestEmotion(
    const EmotionCalibrationDiagnostics& diagnostics
) -> std::optional<Emotion>
{
    if (!diagnostics.weakestTarget || diagnostics.weakestTargetAccuracy >= hardestEmotionAccuracy ||
        static_cast<std::size_t>(*diagnostics.weakestTarget) >= EmotionCalibration::emotions.size())
    {
        return std::nullopt;
    }
    return EmotionCalibration::emotions.at(static_cast<std::size_t>(*diagnostics.weakestTarget));
}

auto finish(
    Processor& processor, const std::optional<EmotionCalibrationProfileStore>& profiles
) -> EmotionCalibrationResult
{
    if (!processor.finishEmotionCalibration())
    {
        return EmotionCalibrationResult::failure(processor.emotionCalibrationDiagnostics());
    }

    const auto diagnostics = processor.emotionCalibrationDiagnostics();
    const bool saved = profiles.has_value() && profiles->save(processor);
    return EmotionCalibrationResult::success(
        saved, profiles.has_value(), diagnostics, hardestEmotion(diagnostics)
    );
}

} // namespace

EmotionCalibration::EmotionCalibration(
    Session& session,
    EmotionCalibrationPresenter& presenter,
    const EmotionCalibrationProfileStore* profiles,
    EmotionCalibrationTiming timing
)
    : session_(session)
    , presenter_(presenter)
    , profiles_(profiles)
    , timing_(timing)
{
}

EmotionCalibration::~EmotionCalibration()
{
    if (isRunning())
    {
        phase_ = Phase::Idle;
        releaseSession();
    }
}

void EmotionCalibration::start()
{
    if (isRunning())
    {
        throw std::logic_error("Emotion calibration is already running.");
    }

    pendingBegin_ =
        session_.execute([](Processor& processor) -> std::optional<EmotionCalibrationResult> {
            if (processor.beginEmotionCalibration())
            {
                return std::nullopt;
            }
            return EmotionCalibrationResult::failure(processor.emotionCalibrationDiagnostics());
        });
    nativeStarted_ = true;
    session_.demand().pin(DetectionType::Emotions);
    session_.scheduler().setOverride(DetectionType::Emotions, Clock::duration::zero());

    cancelRequested_ = false;
    steadySince_.reset();
    phase_ = Phase::Beginning;
}

void EmotionCalibration::cancel()
{
    cancelRequested_ = isRunning();
}

auto EmotionCalibration::isRunning() const -> bool
{
    return phase_ != Phase::Idle;
}

auto EmotionCalibration::update() -> std::optional<EmotionCalibrationResult>
{
    if (!isRunning())
    {
        return std::nullopt;
    }

    try
    {
        if (cancelRequested_ && phase_ != Phase::Finishing)
        {
            stop();
            return EmotionCalibrationResult::cancelled();
        }
        return advance(Clock::now());
    }
    catch (...)
    {
        if (isRunning())
        {
            stop();
        }
        throw;
    }
}

auto EmotionCalibration::advance(
    Clock::time_point now
) -> std::optional<EmotionCalibrationResult>
{
    switch (phase_)
    {
    case Phase::Beginning:
        if (isReady(pendingBegin_))
        {
            if (auto failure = pendingBegin_.get())
            {
                nativeStarted_ = false;
                stop();
                return failure;
            }
            presenter_.show();
            presenter_.showEmotion(emotions.front());
            presenter_.showProgress(0.0F);
            nextPoll_ = now;
            phase_ = Phase::WaitingForFace;
        }
        break;
    case Phase::WaitingForFace:
        waitForSteadyFace(now);
        break;
    case Phase::SettingTarget:
        if (isReady(pendingCommand_))
        {
            pendingCommand_.get();
            targetStart_ = now;
            nextPoll_ = now;
            phase_ = Phase::CollectingTarget;
        }
        break;
    case Phase::CollectingTarget:
        collectTarget(now);
        break;
    case Phase::Finishing:
        if (isReady(pendingResult_))
        {
            auto result = pendingResult_.get();
            nativeStarted_ = false;
            stop();
            return result;
        }
        break;
    case Phase::Idle:
        break;
    }

    return std::nullopt;
}

void EmotionCalibration::waitForSteadyFace(
    Clock::time_point now
)
{
    if (now < nextPoll_)
    {
        return;
    }
    nextPoll_ = now + timing_.readinessPoll;

    if (session_.latest()->emotions.status != EmotionStatus::Calibrating)
    {
        steadySince_.reset();
        presenter_.showInstruction("Position your face in the camera view");
        presenter_.showStatus("Waiting for a face");
        return;
    }

    if (!steadySince_)
    {
        steadySince_ = now;
    }
    presenter_.showInstruction("Face detected. Get ready to act each emotion");
    presenter_.showStatus("Hold still before emotion calibration");

    if (now - *steadySince_ >= timing_.steadyFace)
    {
        beginTarget(0);
    }
}

void EmotionCalibration::beginTarget(
    std::size_t index
)
{
    const Emotion emotion = emotions.at(index);
    targetIndex_ = index;

    presenter_.showEmotion(emotion);
    presenter_.showProgress(0.0F);
    presenter_.showInstruction(text::emotionCalibrationTip(emotion));

    pendingCommand_ = session_.execute([emotion](Processor& processor) -> void {
        processor.setEmotionCalibrationTarget(emotion);
    });
    phase_ = Phase::SettingTarget;
}

void EmotionCalibration::collectTarget(
    Clock::time_point now
)
{
    if (!pendingProgress_.valid())
    {
        if (now >= nextPoll_)
        {
            pendingProgress_ =
                session_.execute([](Processor& processor) -> EmotionCalibrationProgress {
                    return processor.emotionCalibrationProgress();
                });
        }
        return;
    }

    if (!isReady(pendingProgress_))
    {
        return;
    }

    const EmotionCalibrationProgress progress = pendingProgress_.get();
    const auto elapsed = now - targetStart_;
    presenter_.showProgress(
        std::min(
            1.0F,
            std::chrono::duration<float>(elapsed).count() /
                std::chrono::duration<float>(timing_.perEmotion).count()
        )
    );
    presenter_.showStatus(
        "Emotion " + position(targetIndex_) + ": " +
        std::to_string(progress.samplesForCurrentTarget) + "/" +
        std::to_string(progress.requiredSamplesPerTarget) + " usable frames"
    );

    const bool held = elapsed >= timing_.perEmotion && progress.currentTargetComplete();
    if (!held && elapsed < timing_.maxPerEmotion)
    {
        nextPoll_ = now + timing_.progressPoll;
        return;
    }

    if (targetIndex_ + 1 < emotions.size())
    {
        beginTarget(targetIndex_ + 1);
        return;
    }

    pendingResult_ = session_.execute(
        [profiles = profiles_ != nullptr ? std::optional(*profiles_) : std::nullopt](
            Processor& processor
        ) -> EmotionCalibrationResult { return finish(processor, profiles); }
    );
    phase_ = Phase::Finishing;
}

void EmotionCalibration::releaseSession()
{
    session_.scheduler().clearOverride(DetectionType::Emotions);
    session_.demand().unpin(DetectionType::Emotions);

    pendingBegin_ = {};
    pendingCommand_ = {};
    pendingProgress_ = {};
    pendingResult_ = {};

    if (std::exchange(nativeStarted_, false))
    {
        session_.execute([](Processor& processor) -> void {
            processor.cancelEmotionCalibration();
        });
    }
}

void EmotionCalibration::stop()
{
    phase_ = Phase::Idle;
    cancelRequested_ = false;
    releaseSession();
    presenter_.hide();
}

} // namespace ufeel
