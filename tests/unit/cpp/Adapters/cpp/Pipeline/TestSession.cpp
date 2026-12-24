#include "Adapters/cpp/TestSupport/Eventually.hpp"
#include "Adapters/cpp/TestSupport/FakeProcessor.hpp"
#include "DataProcessor.hpp"
#include "opencv2/core/hal/interface.h"
#include "opencv2/core/mat.hpp"
#include "opencv2/core/types.hpp"
#include "ufeel/Model/Detection.hpp"
#include "ufeel/Model/EmotionResult.hpp"
#include "ufeel/Model/Flags.hpp"
#include "ufeel/Model/Frame.hpp"
#include "ufeel/Model/FrameSource.hpp"
#include "ufeel/Model/HeartRateResult.hpp"
#include "ufeel/Model/SpeechToTextResult.hpp"
#include "ufeel/Model/Status.hpp"
#include "ufeel/Native/Processor.hpp"
#include "ufeel/Pipeline/Clock.hpp"
#include "ufeel/Pipeline/Session.hpp"
#include "ufeel/Pipeline/Snapshot.hpp"

#include <atomic>
#include <cstdint>
#include <future>
#include <gtest/gtest.h>
#include <memory>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

TEST(
    SessionTest, PublishesTrackedHands
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    session.demand().pin(ufeel::DetectionType::HandTracking);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->handTracking.isValid();
    }));
    EXPECT_EQ(session.latest()->handTracking.hands.front().id, 1);
    EXPECT_NE(session.latest()->handTrackingTiming.capturedAt, ufeel::Clock::time_point{});
}

TEST(
    SessionTest, PublishesTheTrackedBody
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    session.demand().pin(ufeel::DetectionType::BodyTracking);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->bodyTracking.isValid();
    }));
    EXPECT_NE(session.latest()->bodyTrackingTiming.capturedAt, ufeel::Clock::time_point{});
}

TEST(
    SessionTest, PublishesPinnedFeatureResults
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    session.demand().pin(ufeel::DetectionType::HeartRate);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool { return session.latest()->heartRate.isValid(); }));
    EXPECT_EQ(session.latest()->heartRate.bpm, 73U);
    EXPECT_TRUE(session.latest()->message.empty());
}

TEST(
    SessionTest, RunsImageFeaturesOnCapturedFrames
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->frame = cv::Mat(4, 4, CV_8UC3, cv::Scalar::all(10));
    std::atomic<int> capturedFrames = 0;
    ufeel::Session session(
        std::move(processor),
        {.onFrameCaptured = [&capturedFrames](ufeel::Processor&) -> void { ++capturedFrames; }}
    );
    session.demand().pin(ufeel::DetectionType::Emotions);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool { return session.latest()->emotions.isValid(); }));
    EXPECT_TRUE(session.latest()->frameAvailable);
    EXPECT_FLOAT_EQ(session.latest()->emotions.scores.at("joy"), 0.75F);
    EXPECT_GT(capturedFrames.load(), 0);
}

TEST(
    SessionTest, ReportsAnUnavailableCamera
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->updateFrameStatus = DataProcessorStatus::FrameUnavailable;
    ufeel::Session session(std::move(processor));
    session.demand().pin(ufeel::DetectionType::Emotions);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->message == "Camera frame unavailable";
    }));
    EXPECT_FALSE(session.latest()->frameAvailable);
    EXPECT_EQ(session.latest()->emotions.status, ufeel::EmotionStatus::FrameUnavailable);
}

TEST(
    SessionTest, ReportsACameraThatCannotBeOpened
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->updateFrameStatus = DataProcessorStatus::CameraUnavailable;
    ufeel::Session session(std::move(processor));
    session.demand().pin(ufeel::DetectionType::Emotions);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->message == "Camera unavailable, reconnecting";
    }));
    EXPECT_EQ(session.latest()->frameStatus, ufeel::Status::CameraUnavailable);
    EXPECT_FALSE(session.latest()->frameAvailable);

    backend->frame = cv::Mat(4, 4, CV_8UC3, cv::Scalar::all(10));
    backend->updateFrameStatus = DataProcessorStatus::Ok;
    ASSERT_TRUE(eventually([&session] -> bool { return session.latest()->emotions.isValid(); }));
    EXPECT_EQ(session.latest()->frameStatus, ufeel::Status::Ok);
}

TEST(
    SessionTest, TimesEachFeatureFromItsCapture
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->frame = cv::Mat(4, 4, CV_8UC3, cv::Scalar::all(10));
    ufeel::Session session(std::move(processor));
    EXPECT_EQ(session.latest()->emotionsTiming.capturedAt, ufeel::Clock::time_point());
    session.demand().pin(ufeel::DetectionType::Emotions | ufeel::DetectionType::HeartRate);
    const auto started = ufeel::Clock::now();

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool {
        const auto latest = session.latest();
        return latest->emotions.isValid() && latest->heartRate.isValid();
    }));
    const auto latest = session.latest();
    EXPECT_GE(latest->emotionsTiming.capturedAt, started);
    EXPECT_GE(latest->heartRateTiming.capturedAt, started);
    EXPECT_GE(latest->emotionsTiming.processingTime, ufeel::Clock::duration::zero());
    EXPECT_EQ(latest->eyeTrackingTiming.capturedAt, ufeel::Clock::time_point());
}

TEST(
    SessionTest, ReportsUnsupportedFeaturesFromTheStart
)
{
    auto [backend, processor] =
        makeFakeProcessor(ufeel::FrameSourceKind::Camera, HeartRate | Speech);
    ufeel::Session session(std::move(processor));

    EXPECT_FALSE(ufeel::hasAny(session.supportedFeatures(), ufeel::DetectionType::HeartRate));
    EXPECT_FALSE(ufeel::hasAny(session.supportedFeatures(), ufeel::DetectionType::SpeechToText));
    EXPECT_TRUE(ufeel::hasAll(session.supportedFeatures(), ufeel::imageDetectionTypes));
    EXPECT_EQ(session.latest()->sequence, 0U);
    EXPECT_EQ(session.latest()->heartRate.status, ufeel::HeartRateStatus::UnsupportedFeature);
    EXPECT_EQ(session.latest()->speechToText.status, ufeel::SpeechToTextStatus::UnsupportedFeature);

    session.demand().pin(ufeel::DetectionType::HeartRate | ufeel::DetectionType::Emotions);
    backend->frame = cv::Mat(4, 4, CV_8UC3, cv::Scalar::all(10));
    session.start();

    ASSERT_TRUE(eventually([&session] -> bool { return session.latest()->emotions.isValid(); }));
    EXPECT_EQ(session.latest()->heartRate.status, ufeel::HeartRateStatus::UnsupportedFeature);

    session.setSpeechToTextEnabled(true).get();
    session.setSpeechToTextEnabled(false).get();
    EXPECT_EQ(session.latest()->speechToText.status, ufeel::SpeechToTextStatus::UnsupportedFeature);
}

TEST(
    SessionTest, ProcessesSubmittedFramesOfAnExternalSource
)
{
    auto [backend, processor] = makeFakeProcessor(ufeel::FrameSourceKind::External);
    backend->updateFrameStatus = DataProcessorStatus::FrameUnavailable;
    ufeel::Session session(std::move(processor));
    session.demand().pin(ufeel::DetectionType::Emotions);

    session.start();
    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->emotions.status == ufeel::EmotionStatus::FrameUnavailable &&
               session.latest()->sequence > 0;
    }));

    session.submitFrame(
        ufeel::Frame{
            .data = std::vector<std::uint8_t>(48, 10),
            .width = 4,
            .height = 4,
            .channels = 3,
            .stride = 12,
        }
    );

    ASSERT_TRUE(eventually([&session] -> bool { return session.latest()->emotions.isValid(); }));
    EXPECT_TRUE(session.latest()->frameAvailable);
}

TEST(
    SessionTest, ReportsDetectionFailures
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->updateStatus = DataProcessorStatus::InvalidArgument;
    ufeel::Session session(std::move(processor));
    session.demand().pin(ufeel::DetectionType::HeartRate);

    session.start();

    EXPECT_TRUE(eventually([&session] -> bool {
        return session.latest()->message ==
               "Detection failed (InvalidArgument), retrying on the next frame";
    }));
}

TEST(
    SessionTest, ExecutesCommandsOnTheSessionThread
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    auto commandThread = session.execute([](ufeel::Processor&) -> std::thread::id {
        return std::this_thread::get_id();
    });
    auto failure = session.execute([](ufeel::Processor&) -> void {
        throw std::runtime_error("command failure");
    });

    session.start();

    EXPECT_NE(commandThread.get(), std::this_thread::get_id());
    EXPECT_THROW(failure.get(), std::runtime_error);
}

TEST(
    SessionTest, CancelsPendingCommandsWhenDestroyed
)
{
    std::future<int> pending;
    {
        auto [backend, processor] = makeFakeProcessor();
        ufeel::Session session(std::move(processor));
        pending = session.execute([](ufeel::Processor&) -> int { return 1; });
    }

    EXPECT_THROW(pending.get(), std::future_error);
}

TEST(
    SessionTest, RejectsASecondStart
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));

    session.start();

    EXPECT_THROW(session.start(), std::logic_error);
}

TEST(
    SessionTest, TogglesSpeechToText
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    session.start();

    session.setSpeechToTextEnabled(true).get();

    EXPECT_TRUE(session.isSpeechToTextEnabled());
    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->speechToText.isValid();
    }));
    EXPECT_EQ(session.latest()->speechToText.text, "recognized");

    session.setSpeechToTextEnabled(false).get();

    EXPECT_FALSE(session.isSpeechToTextEnabled());
    EXPECT_EQ(session.latest()->speechToText.status, ufeel::SpeechToTextStatus::Disabled);
}

TEST(
    SessionTest, SwapsTheSpeechModel
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    session.start();

    EXPECT_TRUE(session.setSpeechModel("models/vosk-model-small-en-us-0.15").get());
    EXPECT_EQ(backend->speechModelPath, "models/vosk-model-small-en-us-0.15");
    EXPECT_EQ(session.latest()->speechToText.status, ufeel::SpeechToTextStatus::Disabled);

    backend->speechModelStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_FALSE(session.setSpeechModel("missing").get());
}

TEST(
    SessionTest, ListsAndSelectsMicrophones
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    session.start();

    EXPECT_EQ(session.microphones().get().size(), 2U);
    EXPECT_TRUE(session.selectMicrophone("bluez_input.headset").get());
    EXPECT_EQ(session.selectedMicrophoneId(), "bluez_input.headset");
    EXPECT_FALSE(session.selectMicrophone("unplugged").get());
    EXPECT_EQ(session.selectedMicrophoneId(), "bluez_input.headset");
    EXPECT_TRUE(session.selectMicrophone("").get());
    EXPECT_EQ(session.selectedMicrophoneId(), "");
}

TEST(
    SessionTest, NotifiesMicrophoneChanges
)
{
    auto [backend, processor] = makeFakeProcessor();
    backend->microphonesChanged = true;
    std::atomic<bool> notified = false;
    ufeel::Session session(
        std::move(processor),
        {
            .onMicrophonesChanged = [&notified] -> void { notified = true; },
        }
    );

    session.start();

    EXPECT_TRUE(eventually([&notified] -> bool { return notified.load(); }));
}

TEST(
    SessionTest, KeepsRunningWhenTheSnapshotCallbackThrows
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(
        std::move(processor),
        {
            .onSnapshot = [](const std::shared_ptr<const ufeel::Snapshot>&) -> void {
                throw std::runtime_error("snapshot handler failed");
            },
        }
    );
    session.demand().pin(ufeel::DetectionType::HeartRate);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->message ==
               "snapshot handler failed. Snapshot handler failed: snapshot handler failed";
    }));
    EXPECT_EQ(session.execute([](ufeel::Processor&) -> int { return 1; }).get(), 1);
}

TEST(
    SessionTest, KeepsRunningWhenTheSnapshotCallbackThrowsAnUnknownType
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(
        std::move(processor),
        {
            .onSnapshot = [](const std::shared_ptr<const ufeel::Snapshot>&) -> void { throw 1; },
        }
    );
    session.demand().pin(ufeel::DetectionType::HeartRate);

    session.start();

    ASSERT_TRUE(eventually([&session] -> bool {
        return session.latest()->message == "Unknown error. Snapshot handler failed";
    }));
    EXPECT_EQ(session.execute([](ufeel::Processor&) -> int { return 1; }).get(), 1);
}

TEST(
    SessionTest, ListsAndSelectsCamerasOnTheSessionThread
)
{
    auto [backend, processor] = makeFakeProcessor();
    ufeel::Session session(std::move(processor));
    session.start();

    EXPECT_EQ(session.cameras().get().size(), 2U);
    EXPECT_TRUE(session.selectCamera({.id = "/dev/video2", .width = 640, .height = 480}).get());
    EXPECT_EQ(backend->selectedCamera.path, "/dev/video2");
    EXPECT_EQ(backend->selectedCamera.width, 640);
    backend->selectCameraStatus = DataProcessorStatus::InvalidArgument;
    EXPECT_FALSE(session.selectCamera({.id = "unplugged"}).get());
}
