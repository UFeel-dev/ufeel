#include "DataProcessor.hpp"
#include "Emotions/EmotionResult.hpp"
#include "EyeTracking/EyeTrackingDetector.hpp"
#include "HeartRate/HeartRateSource.hpp"
#include "HeartRate/SensorHeartRateSource.hpp"
#include "HeartRate/UFeelHeartRateStatus.hpp"
#include "HeartRate/WatchHeartRateSource.hpp"
#include "Library/HeartRate/TestSupport/HeartRateTestHelpers.hpp"
#include "Library/HeartRate/TestSupport/LocalHttpServer.hpp"
#include "Library/SpeechToText/TestSupport/WavAudioSource.hpp"
#include "Library/TestSupport/Fixtures.hpp"
#include "SpeechToText/AudioSource.hpp"
#include "Utils/FrameSource.hpp"
#include "opencv2/core/mat.hpp"
#include "opencv2/imgproc.hpp"
#include "opencv2/videoio.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <gtest/gtest.h>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifndef UFEEL_TEST_MODEL_DIR
#define UFEEL_TEST_MODEL_DIR ""
#endif // UFEEL_TEST_MODEL_DIR
#ifndef UFEEL_TEST_SPEECH_MODEL_DIR
#define UFEEL_TEST_SPEECH_MODEL_DIR ""
#endif // UFEEL_TEST_SPEECH_MODEL_DIR

namespace
{

auto createProcessor(
    std::function<bool(cv::Mat&)> frameReader,
    std::unique_ptr<AudioSource> audioSource,
    std::vector<std::unique_ptr<HeartRateSource>> heartRateSources
) -> DataProcessor
{
    return {
        UFEEL_TEST_MODEL_DIR,
        UFEEL_TEST_SPEECH_MODEL_DIR,
        DataProcessorDevices{
            .frameReader = std::move(frameReader),
            .audioSource = std::move(audioSource),
            .heartRateSources = std::move(heartRateSources),
        },
    };
}

auto watchSources() -> std::vector<std::unique_ptr<HeartRateSource>>
{
    std::vector<std::unique_ptr<HeartRateSource>> sources;
    sources.push_back(std::make_unique<WatchHeartRateSource>(0));
    return sources;
}

auto createProcessorWithoutSpeech(
    std::function<bool(cv::Mat&)> frameReader
) -> DataProcessor
{
    return {
        UFEEL_TEST_MODEL_DIR,
        "",
        DataProcessorDevices{
            .frameReader = std::move(frameReader),
            .heartRateSources = watchSources(),
        },
    };
}

auto createProcessor(
    std::vector<cv::Mat> frames
) -> DataProcessor
{
    return createProcessor(
        frameSequence(std::move(frames)),
        std::make_unique<WavAudioSource>(std::vector<int16_t>{}),
        watchSources()
    );
}

auto transcribe(
    std::vector<int16_t> samples,
    double sampleRate = AudioSource::defaultSampleRate,
    const std::vector<std::string>& vocabulary = {}
) -> SpeechToTextResult
{
    auto audioSource = std::make_unique<WavAudioSource>(std::move(samples), sampleRate);
    auto* audio = audioSource.get();
    auto processor = createProcessor(frameSequence({}), std::move(audioSource), watchSources());

    if (!vocabulary.empty())
    {
        EXPECT_EQ(processor.setSpeechVocabulary(vocabulary), DataProcessorStatus::Ok);
    }
    processor.toggleSpeechToText(true);
    EXPECT_TRUE(audio->waitUntilDrained());
    EXPECT_EQ(processor.updateSpeechToText(), DataProcessorStatus::Ok);
    return processor.getSpeechToText();
}

auto createProcessor(
    const FrameSource& frameSource
) -> DataProcessor
{
    return {
        UFEEL_TEST_MODEL_DIR,
        "",
        DataProcessorDevices{.frameSource = frameSource, .heartRateSources = watchSources()},
    };
}

auto writeVideo(
    const std::filesystem::path& path, const std::vector<cv::Mat>& frames, double framesPerSecond
) -> bool
{
    cv::VideoWriter writer(
        path.string(),
        cv::VideoWriter::fourcc('M', 'J', 'P', 'G'),
        framesPerSecond,
        frames.front().size()
    );
    if (!writer.isOpened())
    {
        return false;
    }
    for (const auto& frame : frames)
    {
        writer.write(frame);
    }
    return true;
}

auto smallFaceVideo(
    const std::string& name
) -> std::filesystem::path
{
    cv::Mat face;
    cv::resize(loadFaceFrame(), face, cv::Size(128, 128));
    const auto path = std::filesystem::temp_directory_path() / name;
    EXPECT_TRUE(writeVideo(path, {face, face, face}, 20.0));
    return path;
}

auto waitForHeartRate(
    DataProcessor& processor, std::uint32_t bpm
) -> HeartRateResult
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (std::chrono::steady_clock::now() < deadline)
    {
        processor.updateHeartRate();
        if (processor.getHeartRate().status == HeartRateStatus::Valid &&
            processor.getHeartRate().bpm == bpm)
        {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return processor.getHeartRate();
}

} // namespace

TEST(
    DataProcessorFixtureTest, FaceFrameReportsHappyEmotionAndUncalibratedGaze
)
{
    auto processor = createProcessor({loadFaceFrame()});

    ASSERT_EQ(processor.update(Emotions | EyeTracking), DataProcessorStatus::Ok);

    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::Valid);
    EXPECT_TRUE(processor.getEmotions().emotions.contains("happy"));
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::NotCalibrated);
}

TEST(
    DataProcessorFixtureTest, FaceFrameReportsThatAFaceIsPresent
)
{
    auto processor = createProcessor({loadFaceFrame(), makeBlankFrame()});

    ASSERT_EQ(processor.update(Emotions), DataProcessorStatus::Ok);
    EXPECT_TRUE(processor.getEmotions().facePresent());
    ASSERT_EQ(processor.update(Emotions), DataProcessorStatus::Ok);
    EXPECT_FALSE(processor.getEmotions().facePresent());
}

TEST(
    DataProcessorFixtureTest, GreyscaleFaceFrameIsProcessedLikeColourFrame
)
{
    auto processor = createProcessor({makeGreyscaleFaceFrame()});

    ASSERT_EQ(processor.update(Emotions | EyeTracking), DataProcessorStatus::Ok);

    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::Valid);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::NotCalibrated);
}

TEST(
    DataProcessorFixtureTest, FramesWithoutUsableFaceReportFaceUnavailable
)
{
    auto processor = createProcessor({makeBlankFrame(), makeSmallFaceFrame()});

    for (int frame = 0; frame < 2; ++frame)
    {
        ASSERT_EQ(processor.update(Emotions | EyeTracking), DataProcessorStatus::Ok);
        EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FaceUnavailable);
        EXPECT_TRUE(processor.getEmotions().emotions.empty());
        EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FaceUnavailable);
    }

    EXPECT_EQ(processor.update(Emotions | EyeTracking), DataProcessorStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEyeTracking().status, EyeTrackingStatus::FrameUnavailable);
}

TEST(
    DataProcessorFixtureTest, TranscribesSpokenSentence
)
{
    const auto result = transcribe(readWav(resourcePath("turn_on_the_light.wav")));

    EXPECT_EQ(result.status, SpeechToTextStatus::Valid);
    EXPECT_EQ(result.text, "turn on the light");
}

TEST(
    DataProcessorFixtureTest, TranscribesMicrophonesCapturingAboveSixteenKilohertz
)
{
    constexpr std::size_t factor = 3;
    const auto samples = readWav(resourcePath("turn_on_the_light.wav"));
    std::vector<int16_t> upsampled;
    upsampled.reserve(samples.size() * factor);
    for (const auto sample : samples)
    {
        upsampled.insert(upsampled.end(), factor, sample);
    }

    const auto result = transcribe(
        std::move(upsampled), AudioSource::defaultSampleRate * static_cast<double>(factor)
    );

    EXPECT_EQ(result.status, SpeechToTextStatus::Valid);
    EXPECT_EQ(result.text, "turn on the light");
}

TEST(
    DataProcessorFixtureTest, ReportsNoSpeechForSilence
)
{
    const auto result = transcribe(
        std::vector<int16_t>(static_cast<std::size_t>(AudioSource::defaultSampleRate) * 2)
    );

    EXPECT_EQ(result.status, SpeechToTextStatus::NoSpeech);
    EXPECT_TRUE(result.text.empty());
}

TEST(
    DataProcessorFixtureTest, ReadsHeartRateFromLocalSensor
)
{
    const LocalHttpServer sensor(200, R"({"bpm": 72})");
    ASSERT_TRUE(sensor.isReady());
    std::vector<std::unique_ptr<HeartRateSource>> sources;
    sources.push_back(std::make_unique<SensorHeartRateSource>(sensor.url()));
    auto processor = createProcessor(
        frameSequence({}),
        std::make_unique<WavAudioSource>(std::vector<int16_t>{}),
        std::move(sources)
    );

    const auto result = waitForHeartRate(processor, 72);

    EXPECT_EQ(result.status, HeartRateStatus::Valid);
    EXPECT_EQ(result.bpm, 72U);
}

TEST(
    DataProcessorFixtureTest, ReadsHeartRateFromWatchPacket
)
{
    auto watch = std::make_unique<WatchHeartRateSource>(0);
    const auto port = watch->port();
    ASSERT_NE(port, 0U);
    std::vector<std::unique_ptr<HeartRateSource>> sources;
    sources.push_back(std::move(watch));
    auto processor = createProcessor(
        frameSequence({}),
        std::make_unique<WavAudioSource>(std::vector<int16_t>{}),
        std::move(sources)
    );

    ASSERT_TRUE(sendHeartRatePacket(port, "84", 2));
    const auto result = waitForHeartRate(processor, 84);

    EXPECT_EQ(result.status, HeartRateStatus::Valid);
    EXPECT_EQ(result.bpm, 84U);
}

TEST(
    DataProcessorFixtureTest, ProcessesTheCurrentFrameWithoutCapturingAnother
)
{
    auto processor = createProcessor({loadFaceFrame(), makeBlankFrame()});

    EXPECT_EQ(processor.updateFromCurrentFrame(Emotions), DataProcessorStatus::FrameUnavailable);
    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::FrameUnavailable);

    ASSERT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
    ASSERT_EQ(processor.updateFromCurrentFrame(Emotions), DataProcessorStatus::Ok);
    EXPECT_TRUE(processor.getEmotions().facePresent());
    ASSERT_EQ(processor.updateFromCurrentFrame(Emotions), DataProcessorStatus::Ok);
    EXPECT_TRUE(processor.getEmotions().facePresent());

    ASSERT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
    ASSERT_EQ(processor.updateFromCurrentFrame(Emotions), DataProcessorStatus::Ok);
    EXPECT_FALSE(processor.getEmotions().facePresent());
}

TEST(
    DataProcessorFixtureTest, RunsWithoutASpeechModel
)
{
    auto processor = createProcessorWithoutSpeech(frameSequence({loadFaceFrame()}));

    EXPECT_FALSE(processor.isSupported(Speech));
    EXPECT_TRUE(processor.isSupported(Emotions | EyeTracking | HeartRate));
    EXPECT_EQ(processor.update(Speech), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.updateSpeechToText(), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.updateMicrophones(), DataProcessorStatus::UnsupportedFeature);
    EXPECT_EQ(processor.selectMicrophone(""), DataProcessorStatus::UnsupportedFeature);
    processor.toggleSpeechToText(true);
    EXPECT_EQ(processor.getSpeechToText().status, SpeechToTextStatus::Disabled);
    EXPECT_EQ(processor.update(Emotions), DataProcessorStatus::Ok);
}

TEST(
    DataProcessorFixtureTest, TranscribesASentenceOfTheVocabulary
)
{
    const auto result = transcribe(
        readWav(resourcePath("turn_on_the_light.wav")),
        AudioSource::defaultSampleRate,
        {"open the door", "turn on the light"}
    );

    EXPECT_EQ(result.status, SpeechToTextStatus::Valid);
    EXPECT_EQ(result.text, "turn on the light");
}

TEST(
    DataProcessorFixtureTest, SwapsTheSpeechModelWhileListening
)
{
    auto audioSource =
        std::make_unique<WavAudioSource>(readWav(resourcePath("turn_on_the_light.wav")));
    auto* audio = audioSource.get();
    audio->hold();
    auto processor = createProcessor(frameSequence({}), std::move(audioSource), watchSources());
    processor.toggleSpeechToText(true);

    ASSERT_EQ(
        processor.setSpeechModel(UFEEL_TEST_FRENCH_SPEECH_MODEL_DIR), DataProcessorStatus::Ok
    );
    EXPECT_EQ(processor.setSpeechVocabulary({"ouvre la porte"}), DataProcessorStatus::Ok);
    EXPECT_EQ(
        processor.setSpeechModel("missing-speech-model"), DataProcessorStatus::InvalidArgument
    );
    EXPECT_EQ(processor.setSpeechModel(""), DataProcessorStatus::InvalidArgument);
    ASSERT_EQ(processor.setSpeechModel(UFEEL_TEST_SPEECH_MODEL_DIR), DataProcessorStatus::Ok);
    ASSERT_EQ(
        processor.setSpeechVocabulary({"open the door", "turn on the light"}),
        DataProcessorStatus::Ok
    );

    audio->release();
    ASSERT_TRUE(audio->waitUntilDrained());
    EXPECT_EQ(processor.updateSpeechToText(), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.getSpeechToText().text, "turn on the light");
    processor.toggleSpeechToText(false);
}

TEST(
    DataProcessorFixtureTest, RejectsAVocabularyWithoutKnownWords
)
{
    auto processor = createProcessor(std::vector<cv::Mat>{});

    EXPECT_EQ(
        processor.setSpeechVocabulary({"qxzvwk", "zzqqxx yyzzqq"}),
        DataProcessorStatus::InvalidArgument
    );
    EXPECT_EQ(processor.setSpeechVocabulary({}), DataProcessorStatus::Ok);
    EXPECT_EQ(
        processor.setSpeechClearDelay(std::chrono::milliseconds(-1)),
        DataProcessorStatus::InvalidArgument
    );
    EXPECT_EQ(
        processor.setSpeechClearDelay(std::chrono::milliseconds(500)), DataProcessorStatus::Ok
    );
}

TEST(
    DataProcessorFixtureTest, WithoutASpeechModelSpeechSettingsAreUnsupported
)
{
    auto processor = createProcessorWithoutSpeech(frameSequence({}));

    EXPECT_EQ(
        processor.supportedDetections(),
        Emotions | EyeTracking | HeartRate | HandTracking | BodyTracking | FaceRecognition
    );
    EXPECT_EQ(
        processor.setSpeechVocabulary({"turn on the light"}),
        DataProcessorStatus::UnsupportedFeature
    );
    EXPECT_EQ(
        processor.setSpeechClearDelay(std::chrono::milliseconds(500)),
        DataProcessorStatus::UnsupportedFeature
    );
    EXPECT_EQ(
        processor.setSpeechModel(UFEEL_TEST_SPEECH_MODEL_DIR),
        DataProcessorStatus::UnsupportedFeature
    );
}

TEST(
    DataProcessorFixtureTest, FaceFrameReportsScoresAndTheFaceBox
)
{
    auto processor = createProcessor({loadFaceFrame()});

    ASSERT_EQ(processor.update(Emotions), DataProcessorStatus::Ok);

    const auto& result = processor.getEmotions();
    ASSERT_TRUE(result.face.has_value());
    const auto& face = result.face.value();
    EXPECT_GT(face.width, 0.0F);
    EXPECT_GT(face.height, 0.0F);
    EXPECT_LE(face.x + face.width, 1.0F);
    EXPECT_LE(face.y + face.height, 1.0F);
    ASSERT_FALSE(result.scores.empty());
    EXPECT_TRUE(result.scores.contains("happy"));
    const float total = std::accumulate(
        result.scores.begin(),
        result.scores.end(),
        0.0F,
        [](float sum, const auto& score) -> float { return sum + score.second; }
    );
    EXPECT_NEAR(total, 1.0F, 0.01F);
}

TEST(
    DataProcessorFixtureTest, BlankFrameHasNoScoresNorFaceBox
)
{
    auto processor = createProcessor({makeBlankFrame()});

    ASSERT_EQ(processor.update(Emotions), DataProcessorStatus::Ok);

    EXPECT_FALSE(processor.getEmotions().face.has_value());
    EXPECT_TRUE(processor.getEmotions().scores.empty());
}

TEST(
    DataProcessorFixtureTest, ExternalSourceProcessesTheFramesItIsGiven
)
{
    auto processor = createProcessor(FrameSource{.kind = FrameSourceKind::External});

    EXPECT_EQ(processor.updateFrame(), DataProcessorStatus::FrameUnavailable);
    ASSERT_EQ(processor.setFrame(loadFaceFrame()), DataProcessorStatus::Ok);
    EXPECT_EQ(processor.updateFrame(), DataProcessorStatus::FrameUnavailable);
    ASSERT_EQ(processor.updateFromCurrentFrame(Emotions), DataProcessorStatus::Ok);

    EXPECT_EQ(processor.getEmotions().status, EmotionStatus::Valid);
}

TEST(
    DataProcessorFixtureTest, VideoFileSourcePlaysAtItsFrameRate
)
{
    const auto path = smallFaceVideo("ufeel-test-video-rate.avi");
    {
        auto processor = createProcessor(
            FrameSource{
                .kind = FrameSourceKind::VideoFile, .videoPath = path.string(), .loop = false}
        );

        const auto start = std::chrono::steady_clock::now();
        for (int frame = 0; frame < 3; ++frame)
        {
            ASSERT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;

        EXPECT_GE(elapsed, std::chrono::milliseconds(90));
        EXPECT_EQ(processor.getFrame().size(), cv::Size(128, 128));
        EXPECT_EQ(processor.updateFrame(), DataProcessorStatus::FrameUnavailable);
    }
    std::filesystem::remove(path);
}

TEST(
    DataProcessorFixtureTest, LoopingVideoFileSourceStartsAgain
)
{
    const auto path = smallFaceVideo("ufeel-test-video-loop.avi");
    {
        auto processor = createProcessor(
            FrameSource{
                .kind = FrameSourceKind::VideoFile, .videoPath = path.string(), .loop = true}
        );

        for (int frame = 0; frame < 7; ++frame)
        {
            ASSERT_EQ(processor.updateFrame(), DataProcessorStatus::Ok);
        }
    }
    std::filesystem::remove(path);
}

TEST(
    DataProcessorFixtureTest, MissingVideoFileFailsCreation
)
{
    EXPECT_THROW(
        createProcessor(
            FrameSource{.kind = FrameSourceKind::VideoFile, .videoPath = "missing-video.avi"}
        ),
        std::runtime_error
    );
}
