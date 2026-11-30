#include "Adapters/cpp/TestSupport/Eventually.hpp"
#include "Adapters/cpp/TestSupport/FakeProcessor.hpp"
#include "Adapters/cpp/TestSupport/TemporaryDirectory.hpp"
#include "Emotions/EmotionCalibrationModel.hpp"
#include "Emotions/EmotionResult.hpp"
#include "Wrapper/support/ProcessorBackendFake.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "ufeel/Calibration/CalibrationOutcome.hpp"
#include "ufeel/Calibration/EmotionCalibration.hpp"
#include "ufeel/Calibration/EmotionCalibrationPresenter.hpp"
#include "ufeel/Calibration/EmotionCalibrationResult.hpp"
#include "ufeel/Configuration/EmotionCalibrationProfileStore.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionCalibration.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Pipeline/Clock.hpp"
#include "ufeel/Pipeline/Session.hpp"

#include <chrono>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

constexpr ufeel::EmotionCalibrationTiming fastTiming{
    .steadyFace = ufeel::Clock::duration::zero(),
    .readinessPoll = ufeel::Clock::duration::zero(),
    .perEmotion = ufeel::Clock::duration::zero(),
    .maxPerEmotion = std::chrono::seconds(5),
    .progressPoll = ufeel::Clock::duration::zero(),
};

class RecordingPresenter final : public ufeel::EmotionCalibrationPresenter
{
public:

    bool visible = false;
    int hides = 0;
    std::vector<ufeel::Emotion> emotions;
    float progress = -1.0F;
    std::string instruction;
    std::string status;

    void show() override
    {
        visible = true;
    }

    void hide() override
    {
        visible = false;
        ++hides;
    }

    void showEmotion(
        ufeel::Emotion emotion
    ) override
    {
        emotions.push_back(emotion);
    }

    void showProgress(
        float fraction
    ) override
    {
        progress = fraction;
    }

    void showInstruction(
        std::string_view text
    ) override
    {
        instruction = text;
    }

    void showStatus(
        std::string_view text
    ) override
    {
        status = text;
    }
};

class EmotionCalibrationTest : public ::testing::Test
{
protected:

    void SetUp() override
    {
        auto [fake, processor] = makeFakeProcessor();
        fake->frame = cv::Mat(4, 4, CV_8UC3, cv::Scalar::all(10));
        fake->emotions = {.status = EmotionStatus::Calibrating, .emotions = {}};
        fake->emotionCalibrationProgress.samplesForCurrentTarget = 20;
        backend_ = fake;
        session_ = std::make_unique<ufeel::Session>(std::move(processor));
    }

    [[nodiscard]] auto backend() const -> ProcessorBackendFake&
    {
        return *backend_;
    }

    [[nodiscard]] auto session() const -> ufeel::Session&
    {
        return *session_;
    }

    static auto runToEnd(
        ufeel::EmotionCalibration& calibration
    ) -> ufeel::EmotionCalibrationResult
    {
        std::optional<ufeel::EmotionCalibrationResult> result;
        static_cast<void>(eventually([&calibration, &result] -> bool {
            result = calibration.update();
            return result.has_value();
        }));
        if (!result.has_value())
        {
            throw std::runtime_error("The calibration did not finish.");
        }
        return *result;
    }

    [[nodiscard]] auto emotionsPinned() const -> bool
    {
        return ufeel::hasAny(session_->demand().active(), ufeel::DetectionType::Emotions);
    }

private:

    ProcessorBackendFake* backend_ = nullptr;
    std::unique_ptr<ufeel::Session> session_;
};

} // namespace

TEST_F(
    EmotionCalibrationTest, RecordsEveryEmotionInOrderAndSavesTheProfile
)
{
    const TemporaryDirectory directory;
    const ufeel::EmotionCalibrationProfileStore profiles(
        directory.path() / "nested" / "profile.txt"
    );
    RecordingPresenter presenter;
    ufeel::EmotionCalibration calibration(session(), presenter, &profiles, fastTiming);
    session().start();

    calibration.start();
    EXPECT_TRUE(calibration.isRunning());
    EXPECT_TRUE(emotionsPinned());
    const ufeel::EmotionCalibrationResult result = runToEnd(calibration);

    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Succeeded);
    EXPECT_TRUE(result.profileSaved);
    EXPECT_EQ(result.hardestEmotion, ufeel::Emotion::Fearful);
    EXPECT_EQ(
        result.message,
        "Emotions calibrated and profile saved. Fearful was hard to tell apart: recalibrate with a "
        "clearer expression"
    );
    EXPECT_EQ(
        backend().emotionCalibrationTargets,
        (std::vector<std::string>{
            "Neutral", "Happy", "Sad", "Angry", "Surprised", "Fearful", "Disgusted"})
    );
    ASSERT_EQ(presenter.emotions.size(), ufeel::EmotionCalibration::emotions.size() + 1);
    EXPECT_EQ(presenter.emotions.back(), ufeel::EmotionCalibration::emotions.back());
    EXPECT_FLOAT_EQ(presenter.progress, 1.0F);
    EXPECT_FALSE(calibration.isRunning());
    EXPECT_FALSE(emotionsPinned());
    EXPECT_FALSE(presenter.visible);
    EXPECT_EQ(presenter.hides, 1);
}

TEST_F(
    EmotionCalibrationTest, NamesNoHardEmotionWhenEveryEmotionIsDistinct
)
{
    backend().emotionCalibrationDiagnostics.weakestTargetAccuracy = 0.9;
    RecordingPresenter presenter;
    ufeel::EmotionCalibration calibration(session(), presenter, nullptr, fastTiming);
    session().start();

    calibration.start();
    const ufeel::EmotionCalibrationResult result = runToEnd(calibration);

    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Succeeded);
    EXPECT_EQ(result.hardestEmotion, std::nullopt);
    EXPECT_EQ(result.message, "Emotions calibrated");
}

TEST_F(
    EmotionCalibrationTest, ReportsDiagnosticsWhenTheFitFails
)
{
    backend().emotionCalibrationFinished = false;
    RecordingPresenter presenter;
    ufeel::EmotionCalibration calibration(session(), presenter, nullptr, fastTiming);
    session().start();

    calibration.start();
    const ufeel::EmotionCalibrationResult result = runToEnd(calibration);

    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Failed);
    ASSERT_TRUE(result.diagnostics.has_value());
    EXPECT_EQ(
        result.diagnostics.value().failureReason,
        ufeel::EmotionCalibrationFailureReason::IndistinctExpressions
    );
    EXPECT_FALSE(presenter.visible);
}

TEST_F(
    EmotionCalibrationTest, StopsRightAwayWithAModelThatCannotBeCalibrated
)
{
    backend().emotionCalibrationSupported = false;
    backend().emotionCalibrationDiagnostics.failureReason =
        EmotionCalibrationFailureReason::UnsupportedModel;
    RecordingPresenter presenter;
    ufeel::EmotionCalibration calibration(session(), presenter, nullptr, fastTiming);
    session().start();

    calibration.start();
    const ufeel::EmotionCalibrationResult result = runToEnd(calibration);

    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Failed);
    ASSERT_TRUE(result.diagnostics.has_value());
    EXPECT_EQ(
        result.diagnostics.value().failureReason,
        ufeel::EmotionCalibrationFailureReason::UnsupportedModel
    );
    EXPECT_TRUE(presenter.emotions.empty());
    EXPECT_FALSE(emotionsPinned());
}

TEST_F(
    EmotionCalibrationTest, WaitsForAFace
)
{
    backend().emotions.status = EmotionStatus::FaceUnavailable;
    RecordingPresenter presenter;
    ufeel::EmotionCalibration calibration(session(), presenter, nullptr, fastTiming);
    session().start();

    calibration.start();

    EXPECT_TRUE(eventually([&calibration, &presenter] -> bool {
        static_cast<void>(calibration.update());
        return presenter.status == "Waiting for a face";
    }));
    EXPECT_TRUE(presenter.visible);
    EXPECT_EQ(presenter.emotions.size(), 1U);
}

TEST_F(
    EmotionCalibrationTest, CancelsOnRequest
)
{
    backend().emotions.status = EmotionStatus::FaceUnavailable;
    RecordingPresenter presenter;
    ufeel::EmotionCalibration calibration(session(), presenter, nullptr, fastTiming);
    session().start();
    calibration.start();
    ASSERT_TRUE(eventually([&calibration, &presenter] -> bool {
        static_cast<void>(calibration.update());
        return presenter.visible;
    }));

    calibration.cancel();
    const ufeel::EmotionCalibrationResult result = runToEnd(calibration);

    EXPECT_EQ(result.outcome, ufeel::CalibrationOutcome::Cancelled);
    EXPECT_FALSE(calibration.isRunning());
    EXPECT_FALSE(presenter.visible);
    EXPECT_FALSE(emotionsPinned());
    EXPECT_EQ(calibration.update(), std::nullopt);
}

TEST_F(
    EmotionCalibrationTest, RejectsASecondStart
)
{
    RecordingPresenter presenter;
    ufeel::EmotionCalibration calibration(session(), presenter, nullptr, fastTiming);

    calibration.start();

    EXPECT_THROW(calibration.start(), std::logic_error);
}

TEST_F(
    EmotionCalibrationTest, ReleasesTheSessionWhenDestroyed
)
{
    RecordingPresenter presenter;
    {
        ufeel::EmotionCalibration calibration(session(), presenter, nullptr, fastTiming);
        calibration.start();
        EXPECT_TRUE(emotionsPinned());
    }

    EXPECT_FALSE(emotionsPinned());
}
