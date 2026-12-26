#include "Library/SpeechToText/TestSupport/WavAudioSource.hpp"
#include "SpeechToText/AudioCapture.hpp"
#include "SpeechToText/PulseSources.hpp"
#include "SpeechToText/SpeechToTextDetector.hpp"
#include "TestDoubles.hpp"
#include "portaudio.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <pa_win_wasapi.h>
#endif

namespace
{

struct FakePaStream
{
    PaStreamCallback* callback = nullptr;
    void* userData = nullptr;
    int channelCount = 0;
    bool active = false;
};

struct FakePortAudioState
{
    PaError initializeResult = paNoError;
    std::vector<speech_to_text_test::FakeInputDevice> devices{{}};
    PaDeviceIndex defaultInputDevice = 0;
    PaHostApiTypeId hostApiType = paALSA;
    bool deviceInfoAvailable = true;
    PaError formatResult = paFormatIsSupported;
    PaError openResult = paNoError;
    PaError startResult = paNoError;
    PaError stopResult = paNoError;
    bool callbackInputAvailable = true;
    unsigned long callbackFrameCount = 1600;
    bool invokeCallbackOnStop = false;
    FakePaStream* stream = nullptr;

    int initializeCount = 0;
    PaDeviceIndex openedDevice = paNoDevice;
    int openedChannelCount = 0;
    double openedSampleRate = 0.0;
    PaDeviceInfo info{};
    PaHostApiInfo hostApi{};
};

auto fakePortAudioState() -> FakePortAudioState&
{
    static FakePortAudioState state;
    return state;
}

auto fakeDevice(
    PaDeviceIndex device
) -> const speech_to_text_test::FakeInputDevice*
{
    const auto& devices = fakePortAudioState().devices;
    if (device < 0 || std::cmp_greater_equal(device, devices.size()))
    {
        return nullptr;
    }

    return &devices.at(static_cast<std::size_t>(device));
}

auto capturedSamples(
    unsigned long frameCount, int channelCount
) -> std::vector<int16_t>
{
    std::vector<int16_t> samples;
    samples.reserve(frameCount * static_cast<std::size_t>(channelCount));
    for (unsigned long frame = 0; frame < frameCount; ++frame)
    {
        for (int channel = 0; channel < channelCount; ++channel)
        {
            samples.push_back(static_cast<int16_t>(100 + (200 * channel)));
        }
    }

    return samples;
}

} // namespace

namespace speech_to_text_test
{

void PortAudioFake::reset()
{
    fakePortAudioState() = {};
}

void PortAudioFake::setInitializeResult(
    PaError error
)
{
    fakePortAudioState().initializeResult = error;
}

void PortAudioFake::setDevices(
    std::vector<FakeInputDevice> devices
)
{
    fakePortAudioState().devices = std::move(devices);
}

void PortAudioFake::setDefaultInputDevice(
    PaDeviceIndex device
)
{
    fakePortAudioState().defaultInputDevice = device;
}

void PortAudioFake::setHostApiType(
    PaHostApiTypeId type
)
{
    fakePortAudioState().hostApiType = type;
}

void PortAudioFake::setDeviceInfoAvailable(
    bool available
)
{
    fakePortAudioState().deviceInfoAvailable = available;
}

void PortAudioFake::setFormatResult(
    PaError error
)
{
    fakePortAudioState().formatResult = error;
}

void PortAudioFake::setOpenResult(
    PaError error
)
{
    fakePortAudioState().openResult = error;
}

void PortAudioFake::setStartResult(
    PaError error
)
{
    fakePortAudioState().startResult = error;
}

void PortAudioFake::setStopResult(
    PaError error
)
{
    fakePortAudioState().stopResult = error;
}

void PortAudioFake::setCallbackInputAvailable(
    bool available
)
{
    fakePortAudioState().callbackInputAvailable = available;
}

void PortAudioFake::setCallbackFrameCount(
    unsigned long frameCount
)
{
    fakePortAudioState().callbackFrameCount = frameCount;
}

void PortAudioFake::invokeCallbackOnStop(
    bool enabled
)
{
    fakePortAudioState().invokeCallbackOnStop = enabled;
}

void PortAudioFake::loseStream()
{
    fakePortAudioState().stream->active = false;
}

auto PortAudioFake::initializeCount() -> int
{
    return fakePortAudioState().initializeCount;
}

auto PortAudioFake::openedDevice() -> PaDeviceIndex
{
    return fakePortAudioState().openedDevice;
}

auto PortAudioFake::openedChannelCount() -> int
{
    return fakePortAudioState().openedChannelCount;
}

auto PortAudioFake::openedSampleRate() -> double
{
    return fakePortAudioState().openedSampleRate;
}

} // namespace speech_to_text_test

auto Pa_Initialize() -> PaError
{
    ++fakePortAudioState().initializeCount;
    return fakePortAudioState().initializeResult;
}

auto Pa_Terminate() -> PaError
{
    return paNoError;
}

auto Pa_GetDefaultInputDevice() -> PaDeviceIndex
{
    return fakePortAudioState().defaultInputDevice;
}

auto Pa_GetDefaultHostApi() -> PaHostApiIndex
{
    return 0;
}

auto Pa_HostApiTypeIdToHostApiIndex(
    PaHostApiTypeId type
) -> PaHostApiIndex
{
    return type == fakePortAudioState().hostApiType ? 0 : paHostApiNotFound;
}

auto Pa_GetHostApiInfo(
    PaHostApiIndex hostApi
) -> const PaHostApiInfo*
{
    FakePortAudioState& state = fakePortAudioState();
    if (hostApi != 0)
    {
        return nullptr;
    }

    state.hostApi = {
        .structVersion = 1,
        .type = state.hostApiType,
        .name = "Fake host API",
        .deviceCount = static_cast<int>(state.devices.size()),
        .defaultInputDevice = state.defaultInputDevice,
        .defaultOutputDevice = paNoDevice,
    };

    return &state.hostApi;
}

auto Pa_HostApiDeviceIndexToDeviceIndex(
    PaHostApiIndex hostApi, int hostApiDeviceIndex
) -> PaDeviceIndex
{
    return hostApi == 0 ? hostApiDeviceIndex : paInvalidHostApi;
}

auto Pa_GetDeviceInfo(
    PaDeviceIndex device
) -> const PaDeviceInfo*
{
    FakePortAudioState& state = fakePortAudioState();
    const auto* fake = fakeDevice(device);
    if (fake == nullptr || !state.deviceInfoAvailable)
    {
        return nullptr;
    }

    state.info = {
        .structVersion = 2,
        .name = fake->name.c_str(),
        .hostApi = 0,
        .maxInputChannels = fake->inputChannels,
        .maxOutputChannels = 0,
        .defaultLowInputLatency = 0.01,
        .defaultLowOutputLatency = 0.1,
        .defaultHighInputLatency = 0.01,
        .defaultHighOutputLatency = 0.1,
        .defaultSampleRate = fake->sampleRates.empty() ? 16000.0 : fake->sampleRates.front(),
    };

    return &state.info;
}

auto Pa_IsFormatSupported(
    const PaStreamParameters* inputParameters,
    const PaStreamParameters* outputParameters,
    double sampleRate
) -> PaError
{
    (void)outputParameters;

    if (fakePortAudioState().formatResult != paFormatIsSupported)
    {
        return fakePortAudioState().formatResult;
    }

    const auto* fake = fakeDevice(inputParameters->device);
    if (fake == nullptr)
    {
        return paInvalidDevice;
    }
    if (inputParameters->channelCount > fake->inputChannels)
    {
        return paInvalidChannelCount;
    }
    if (!fake->sampleRates.empty() &&
        std::ranges::find(fake->sampleRates, sampleRate) == fake->sampleRates.end())
    {
        return paInvalidSampleRate;
    }

    return paFormatIsSupported;
}

auto Pa_OpenStream(
    PaStream** stream,
    const PaStreamParameters* inputParameters,
    const PaStreamParameters* outputParameters,
    double sampleRate,
    unsigned long framesPerBuffer,
    PaStreamFlags streamFlags,
    PaStreamCallback* callback,
    void* userData
) -> PaError
{
    (void)outputParameters;
    (void)framesPerBuffer;
    (void)streamFlags;

    FakePortAudioState& state = fakePortAudioState();
    if (state.openResult != paNoError)
    {
        return state.openResult;
    }

    state.openedDevice = inputParameters->device;
    state.openedChannelCount = inputParameters->channelCount;
    state.openedSampleRate = sampleRate;

    state.stream = new FakePaStream{
        .callback = callback,
        .userData = userData,
        .channelCount = inputParameters->channelCount,
    };
    *stream = reinterpret_cast<PaStream*>(state.stream);

    return paNoError;
}

auto Pa_StartStream(
    PaStream* stream
) -> PaError
{
    if (stream == nullptr)
    {
        return paBadStreamPtr;
    }

    auto* fakeStream = reinterpret_cast<FakePaStream*>(stream);
    if (fakePortAudioState().startResult != paNoError)
    {
        return fakePortAudioState().startResult;
    }

    fakeStream->active = true;

    const auto frameCount = fakePortAudioState().callbackFrameCount;
    const auto samples = capturedSamples(frameCount, fakeStream->channelCount);

    if (fakeStream->callback != nullptr)
    {
        const void* input = fakePortAudioState().callbackInputAvailable ? samples.data() : nullptr;
        fakeStream->callback(input, nullptr, frameCount, nullptr, 0, fakeStream->userData);
    }

    return paNoError;
}

auto Pa_StopStream(
    PaStream* stream
) -> PaError
{
    if (stream == nullptr)
    {
        return paBadStreamPtr;
    }

    auto* fakeStream = reinterpret_cast<FakePaStream*>(stream);
    fakeStream->active = false;

    if (fakePortAudioState().invokeCallbackOnStop && fakeStream->callback != nullptr)
    {
        const auto samples = capturedSamples(1, fakeStream->channelCount);
        fakeStream->callback(samples.data(), nullptr, 1, nullptr, 0, fakeStream->userData);
    }

    return fakePortAudioState().stopResult;
}

auto Pa_CloseStream(
    PaStream* stream
) -> PaError
{
    if (stream == nullptr)
    {
        return paBadStreamPtr;
    }

    delete reinterpret_cast<FakePaStream*>(stream);

    return paNoError;
}

auto Pa_IsStreamActive(
    PaStream* stream
) -> PaError
{
    if (stream == nullptr)
    {
        return paBadStreamPtr;
    }

    auto* fakeStream = reinterpret_cast<FakePaStream*>(stream);

    return fakeStream->active ? 1 : 0;
}

auto Pa_GetErrorText(
    PaError errorCode
) -> const char*
{
    (void)errorCode;
    return "Fake PortAudio error";
}

#ifdef _WIN32
auto PaWasapi_IsLoopback(
    PaDeviceIndex device
) -> int
{
    const auto* fake = fakeDevice(device);

    return fake != nullptr && fake->loopback ? 1 : 0;
}
#endif

namespace
{

class TestSpeechToTextDetector : public ::testing::Test
{
protected:

    void SetUp() override
    {
        speech_to_text_test::VoskFake::reset();
        speech_to_text_test::PortAudioFake::reset();
    }

    auto detectorOnSoundServer() -> std::unique_ptr<SpeechToTextDetector>
    {
        speech_to_text_test::PortAudioFake::setHostApiType(paPulseAudio);
        return std::make_unique<SpeechToTextDetector>(
            modelPath_,
            std::make_unique<AudioCapture>(
                [] -> std::optional<PulseSources> {
                    return PulseSources{.sources = {{.name = "usb", .description = "USB"}}};
                },
                [this] -> std::function<bool()> {
                    return [this] -> bool { return std::exchange(devicesChanged_, false); };
                }
            )
        );
    }

    const std::string modelPath_ = "fake-model";
    bool devicesChanged_ = false;
};

TEST_F(
    TestSpeechToTextDetector, ConstructorCreatesDetector
)
{
    EXPECT_NO_THROW(const SpeechToTextDetector detector(modelPath_));
}

TEST_F(
    TestSpeechToTextDetector, ProcessReturnsEmptyTextInitially
)
{
    const SpeechToTextDetector detector(modelPath_);

    EXPECT_TRUE(detector.process().empty());
}

TEST_F(
    TestSpeechToTextDetector, ToggleFalseDoesNotCrashBeforeStarting
)
{
    SpeechToTextDetector detector(modelPath_);

    EXPECT_NO_THROW(detector.toggle(false));
    EXPECT_TRUE(detector.process().empty());
}

TEST_F(
    TestSpeechToTextDetector, StartFailureLeavesDetectorStopped
)
{
    speech_to_text_test::PortAudioFake::setInitializeResult(paNotInitialized);
    SpeechToTextDetector detector(modelPath_);

    detector.toggle(true);
    detector.toggle(false);

    EXPECT_TRUE(detector.process().empty());
}

TEST_F(
    TestSpeechToTextDetector, ToggleTrueStartsAndStopsDetector
)
{
    SpeechToTextDetector detector(modelPath_);

    speech_to_text_test::VoskFake::setFinalizedResult(R"({"text": "final sentence"})");

    detector.toggle(true);
    detector.toggle(false);

    EXPECT_EQ(detector.process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, EmptyRecognitionAndFinalizationDoNotReplaceText
)
{
    SpeechToTextDetector detector(modelPath_);
    speech_to_text_test::VoskFake::setPartialResult(R"({"partial": ""})");
    speech_to_text_test::VoskFake::setFinalizedResult(R"({"text": ""})");

    detector.toggle(true);
    detector.toggle(false);

    EXPECT_TRUE(detector.process().empty());
}

TEST_F(
    TestSpeechToTextDetector, ToggleTrueCalledMultipleTimesDoesNotCrash
)
{
    SpeechToTextDetector detector(modelPath_);

    EXPECT_NO_THROW({
        detector.toggle(true);
        detector.toggle(true);
        detector.toggle(false);
    });

    EXPECT_EQ(detector.process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, ToggleFalseCalledMultipleTimesDoesNotCrash
)
{
    SpeechToTextDetector detector(modelPath_);

    EXPECT_NO_THROW({
        detector.toggle(true);
        detector.toggle(false);
        detector.toggle(false);
        detector.toggle(false);
    });
}

TEST_F(
    TestSpeechToTextDetector, RejectsMissingAudioSource
)
{
    EXPECT_THROW(SpeechToTextDetector(modelPath_, nullptr), std::invalid_argument);
}

TEST_F(
    TestSpeechToTextDetector, RecognizesInjectedAudioUntilTextExpires
)
{
    auto audioSource =
        std::make_unique<WavAudioSource>(std::vector<int16_t>(AudioCapture::framesPerBuffer));
    auto* audio = audioSource.get();
    SpeechToTextDetector detector(modelPath_, std::move(audioSource));

    detector.toggle(true);
    ASSERT_TRUE(audio->waitUntilDrained());
    const auto now = SpeechToTextDetector::Clock::now();

    EXPECT_EQ(detector.process(now), "hello");
    EXPECT_TRUE(
        detector.process(now + SpeechToTextDetector::kDefaultTextLifetime + std::chrono::seconds(1))
            .empty()
    );

    detector.toggle(false);
    EXPECT_EQ(detector.process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, TextLifetimeIsConfigurable
)
{
    auto audioSource =
        std::make_unique<WavAudioSource>(std::vector<int16_t>(AudioCapture::framesPerBuffer));
    auto* audio = audioSource.get();
    SpeechToTextDetector detector(modelPath_, std::move(audioSource));
    detector.setTextLifetime(std::chrono::milliseconds(100));

    detector.toggle(true);
    ASSERT_TRUE(audio->waitUntilDrained());
    const auto now = SpeechToTextDetector::Clock::now();

    EXPECT_EQ(detector.process(now), "hello");
    EXPECT_TRUE(detector.process(now + std::chrono::milliseconds(200)).empty());
    detector.toggle(false);
}

TEST_F(
    TestSpeechToTextDetector, VocabularyChangeKeepsTheCaptureRunning
)
{
    auto audioSource =
        std::make_unique<WavAudioSource>(std::vector<int16_t>(AudioCapture::framesPerBuffer));
    auto* audio = audioSource.get();
    SpeechToTextDetector detector(modelPath_, std::move(audioSource));

    detector.toggle(true);
    EXPECT_TRUE(detector.setVocabulary({"open the door"}));

    EXPECT_TRUE(audio->waitUntilDrained());
    detector.toggle(false);
}

TEST_F(
    TestSpeechToTextDetector, ModelSwapKeepsTheCaptureRunningWithoutTheOldText
)
{
    auto audioSource = std::make_unique<WavAudioSource>(
        std::vector<int16_t>(AudioCapture::framesPerBuffer), 48000.0
    );
    auto* audio = audioSource.get();
    SpeechToTextDetector detector(modelPath_, std::move(audioSource));

    detector.toggle(true);
    ASSERT_TRUE(audio->waitUntilDrained());
    ASSERT_EQ(detector.process(), "hello");
    speech_to_text_test::VoskFake::setPartialResult(R"({"partial": ""})");

    EXPECT_TRUE(detector.setModel("other-model"));
    EXPECT_TRUE(speech_to_text_test::VoskFake::modelFreed());
    EXPECT_FLOAT_EQ(speech_to_text_test::VoskFake::recognizerSampleRate(), 48000.0F);
    ASSERT_TRUE(audio->waitUntilDrained());
    EXPECT_TRUE(detector.process().empty());

    detector.toggle(false);
    EXPECT_EQ(detector.process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, ModelSwapClearsTheVocabulary
)
{
    SpeechToTextDetector detector(modelPath_);
    ASSERT_TRUE(detector.setVocabulary({"open the door"}));
    ASSERT_FALSE(speech_to_text_test::VoskFake::grammar().empty());

    EXPECT_TRUE(detector.setModel("other-model"));

    EXPECT_TRUE(speech_to_text_test::VoskFake::grammar().empty());
}

TEST_F(
    TestSpeechToTextDetector, FailedModelSwapKeepsTheCurrentModel
)
{
    SpeechToTextDetector detector(modelPath_);
    ASSERT_TRUE(detector.setVocabulary({"open the door"}));
    speech_to_text_test::VoskFake::setModelCreationSucceeds(false);

    EXPECT_FALSE(detector.setModel("missing-model"));

    EXPECT_FALSE(speech_to_text_test::VoskFake::modelFreed());
    EXPECT_FALSE(speech_to_text_test::VoskFake::grammar().empty());
    detector.toggle(true);
    detector.toggle(false);
    EXPECT_EQ(detector.process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, DestructorStopsDetector
)
{
    EXPECT_NO_THROW({
        auto detector = std::make_unique<SpeechToTextDetector>(modelPath_);
        detector->toggle(true);
        detector.reset();
    });
}

TEST_F(
    TestSpeechToTextDetector, RecognizerFollowsTheCaptureSampleRate
)
{
    SpeechToTextDetector detector(
        modelPath_,
        std::make_unique<WavAudioSource>(
            std::vector<int16_t>(AudioCapture::framesPerBuffer), 48000.0
        )
    );

    detector.toggle(true);
    detector.toggle(false);

    EXPECT_FLOAT_EQ(speech_to_text_test::VoskFake::recognizerSampleRate(), 48000.0F);
}

TEST_F(
    TestSpeechToTextDetector, StaysStoppedWhenTheSampleRateCannotBeRecognized
)
{
    SpeechToTextDetector detector(
        modelPath_, std::make_unique<WavAudioSource>(std::vector<int16_t>{}, 48000.0)
    );
    speech_to_text_test::VoskFake::setRecognizerCreationSucceeds(false);

    detector.toggle(true);
    detector.toggle(false);

    EXPECT_TRUE(detector.process().empty());
}

TEST_F(
    TestSpeechToTextDetector, SelectingAMicrophoneRestartsARunningCapture
)
{
    speech_to_text_test::PortAudioFake::setDevices({{.name = "Built-in"}, {.name = "USB"}});
    SpeechToTextDetector detector(modelPath_);

    ASSERT_EQ(detector.microphones().size(), 2U);

    detector.toggle(true);
    EXPECT_EQ(speech_to_text_test::PortAudioFake::openedDevice(), 0);

    EXPECT_TRUE(detector.selectMicrophone("USB"));
    EXPECT_EQ(speech_to_text_test::PortAudioFake::openedDevice(), 1);

    EXPECT_FALSE(detector.selectMicrophone("Unplugged"));
    EXPECT_EQ(speech_to_text_test::PortAudioFake::openedDevice(), 1);

    detector.toggle(false);
    EXPECT_EQ(detector.process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, ListingMicrophonesRestartsARunningCaptureToRescan
)
{
    speech_to_text_test::PortAudioFake::setDevices({{.name = "Built-in"}});
    SpeechToTextDetector detector(modelPath_);
    detector.toggle(true);

    speech_to_text_test::PortAudioFake::setDevices({{.name = "Built-in"}, {.name = "USB"}});
    EXPECT_EQ(detector.microphones().size(), 2U);
    EXPECT_TRUE(detector.selectMicrophone("USB"));
    EXPECT_EQ(speech_to_text_test::PortAudioFake::openedDevice(), 1);

    detector.toggle(false);
    EXPECT_EQ(detector.process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, CaptureStartsOnceAMicrophoneIsPluggedIn
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({});
    auto const detector = detectorOnSoundServer();
    detector->toggle(true);
    EXPECT_EQ(PortAudioFake::openedDevice(), paNoDevice);

    PortAudioFake::setDevices({{.name = "usb"}});
    devicesChanged_ = true;
    EXPECT_TRUE(detector->microphonesChanged());
    EXPECT_FALSE(detector->microphonesChanged());
    EXPECT_EQ(PortAudioFake::openedDevice(), 0);

    detector->toggle(false);
    EXPECT_EQ(detector->process(), "final sentence");
}

TEST_F(
    TestSpeechToTextDetector, ADisabledCaptureStaysStoppedWhenTheMicrophonesChange
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({});
    auto const detector = detectorOnSoundServer();
    detector->toggle(true);
    detector->toggle(false);

    PortAudioFake::setDevices({{.name = "usb"}});
    devicesChanged_ = true;
    EXPECT_TRUE(detector->microphonesChanged());

    EXPECT_EQ(PortAudioFake::openedDevice(), paNoDevice);
}

TEST_F(
    TestSpeechToTextDetector, ALostCaptureRestartsWhenTheMicrophonesChange
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({{.name = "usb"}});
    auto const detector = detectorOnSoundServer();
    detector->toggle(true);
    int const initialized = PortAudioFake::initializeCount();

    devicesChanged_ = true;
    EXPECT_TRUE(detector->microphonesChanged());
    EXPECT_EQ(PortAudioFake::initializeCount(), initialized);

    PortAudioFake::loseStream();
    devicesChanged_ = true;
    EXPECT_TRUE(detector->microphonesChanged());
    EXPECT_EQ(PortAudioFake::initializeCount(), initialized + 1);
}

TEST_F(
    TestSpeechToTextDetector, ACaptureLostAfterTheChangeRestarts
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({{.name = "usb"}});
    auto const detector = detectorOnSoundServer();
    detector->toggle(true);
    devicesChanged_ = true;
    EXPECT_TRUE(detector->microphonesChanged());
    int const initialized = PortAudioFake::initializeCount();

    PortAudioFake::loseStream();
    detector->recoverCapture();

    EXPECT_EQ(PortAudioFake::initializeCount(), initialized + 1);
}

TEST_F(
    TestSpeechToTextDetector, ACaptureThatDeliversNothingRestarts
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({{.name = "usb"}});
    auto const detector = detectorOnSoundServer();
    detector->toggle(true);
    int const initialized = PortAudioFake::initializeCount();

    std::this_thread::sleep_for(AudioCapture::silentTimeout + std::chrono::milliseconds(50));
    detector->recoverCapture();

    EXPECT_EQ(PortAudioFake::initializeCount(), initialized + 1);
}

TEST_F(
    TestSpeechToTextDetector, RetriesLessAndLessOftenWithoutAMicrophone
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({});
    auto const detector = detectorOnSoundServer();
    detector->toggle(true);
    auto now = SpeechToTextDetector::Clock::now();
    int const initialized = PortAudioFake::initializeCount();
    detector->recoverCapture(now);
    EXPECT_EQ(PortAudioFake::initializeCount(), initialized);

    devicesChanged_ = true;
    detector->recoverCapture(now);
    EXPECT_EQ(PortAudioFake::initializeCount(), initialized + 1);
    for (int second = 1; second <= 10; ++second)
    {
        detector->recoverCapture(now + std::chrono::seconds(second));
    }
    EXPECT_EQ(PortAudioFake::initializeCount(), initialized + 4);

    PortAudioFake::setDevices({{.name = "usb"}});
    detector->recoverCapture(now + std::chrono::seconds(60));
    EXPECT_EQ(PortAudioFake::openedDevice(), 0);
}

TEST_F(
    TestSpeechToTextDetector, UsesTheSelectedMicrophoneAgainWhenItComesBack
)
{
    using speech_to_text_test::PortAudioFake;

    const PulseSources both{
        .sources = {{.name = "mic"}, {.name = "headset"}}, .defaultSource = "mic"};
    PulseSources sources = both;
    PortAudioFake::setHostApiType(paPulseAudio);
    PortAudioFake::setDevices({{.name = "Default Source"}, {.name = "mic"}, {.name = "headset"}});
    SpeechToTextDetector detector(
        modelPath_,
        std::make_unique<AudioCapture>(
            [&sources] -> std::optional<PulseSources> { return sources; },
            [this] -> std::function<bool()> {
                return [this] -> bool { return std::exchange(devicesChanged_, false); };
            }
        )
    );
    detector.toggle(true);
    ASSERT_TRUE(detector.selectMicrophone("headset"));
    ASSERT_EQ(PortAudioFake::openedDevice(), 2);

    PortAudioFake::setDevices({{.name = "Default Source"}, {.name = "mic"}});
    sources.sources.pop_back();
    PortAudioFake::loseStream();
    devicesChanged_ = true;
    detector.recoverCapture();
    EXPECT_EQ(PortAudioFake::openedDevice(), 0);

    PortAudioFake::setDevices({{.name = "Default Source"}, {.name = "mic"}, {.name = "headset"}});
    sources = both;
    devicesChanged_ = true;
    detector.recoverCapture();
    EXPECT_EQ(PortAudioFake::openedDevice(), 2);
}

TEST_F(
    TestSpeechToTextDetector, FollowsTheDefaultMicrophone
)
{
    using speech_to_text_test::PortAudioFake;

    PulseSources sources{.sources = {{.name = "mic"}, {.name = "headset"}}, .defaultSource = "mic"};
    PortAudioFake::setHostApiType(paPulseAudio);
    PortAudioFake::setDevices({{.name = "Default Source"}, {.name = "mic"}, {.name = "headset"}});
    SpeechToTextDetector detector(
        modelPath_,
        std::make_unique<AudioCapture>(
            [&sources] -> std::optional<PulseSources> { return sources; },
            [this] -> std::function<bool()> {
                return [this] -> bool { return std::exchange(devicesChanged_, false); };
            }
        )
    );
    detector.toggle(true);
    int const initialized = PortAudioFake::initializeCount();

    devicesChanged_ = true;
    detector.recoverCapture();
    EXPECT_EQ(PortAudioFake::initializeCount(), initialized);

    sources.defaultSource = "headset";
    devicesChanged_ = true;
    detector.recoverCapture();
    EXPECT_EQ(PortAudioFake::initializeCount(), initialized + 1);
}

TEST_F(
    TestSpeechToTextDetector, StartsWhenTheSoundServerComesUpLater
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({});
    bool up = false;
    SpeechToTextDetector detector(
        modelPath_,
        std::make_unique<AudioCapture>(
            [&up] -> std::optional<PulseSources> {
                return up ? std::optional(PulseSources{.sources = {{.name = "usb"}}})
                          : std::nullopt;
            },
            [this] -> std::function<bool()> {
                return [this] -> bool { return std::exchange(devicesChanged_, false); };
            }
        )
    );
    detector.toggle(true);
    EXPECT_EQ(PortAudioFake::openedDevice(), paNoDevice);

    up = true;
    PortAudioFake::setHostApiType(paPulseAudio);
    PortAudioFake::setDevices({{.name = "usb"}});
    devicesChanged_ = true;
    detector.recoverCapture();

    EXPECT_EQ(PortAudioFake::openedDevice(), 0);
}

TEST_F(
    TestSpeechToTextDetector, ListingMicrophonesStartsACaptureThatHadNone
)
{
    using speech_to_text_test::PortAudioFake;

    PortAudioFake::setDevices({});
    SpeechToTextDetector detector(modelPath_);
    detector.toggle(true);

    PortAudioFake::setDevices({{.name = "USB"}});
    EXPECT_EQ(detector.microphones().size(), 1U);
    EXPECT_EQ(PortAudioFake::openedDevice(), 0);
}

TEST_F(
    TestSpeechToTextDetector, SelectingAMicrophoneWhileStoppedDoesNotStartCapture
)
{
    speech_to_text_test::PortAudioFake::setDevices({{.name = "Built-in"}, {.name = "USB"}});
    SpeechToTextDetector detector(modelPath_);

    EXPECT_TRUE(detector.selectMicrophone("USB"));
    EXPECT_EQ(speech_to_text_test::PortAudioFake::openedDevice(), paNoDevice);

    detector.toggle(true);
    EXPECT_EQ(speech_to_text_test::PortAudioFake::openedDevice(), 1);
    detector.toggle(false);
}

TEST_F(
    TestSpeechToTextDetector, UtteranceEventsCarryChangedPartialsThenTheFinal
)
{
    constexpr int16_t halfScale = 16384;
    auto audioSource = std::make_unique<WavAudioSource>(
        std::vector<int16_t>(AudioCapture::framesPerBuffer * 3, halfScale)
    );
    auto* audio = audioSource.get();
    SpeechToTextDetector detector(modelPath_, std::move(audioSource));

    detector.toggle(true);
    ASSERT_TRUE(audio->waitUntilDrained());
    detector.toggle(false);

    const auto partial = detector.pollUtterance();
    ASSERT_TRUE(partial.has_value());
    EXPECT_FALSE(partial.value().isFinal);
    EXPECT_EQ(partial.value().text, "hello");
    EXPECT_FLOAT_EQ(partial.value().peakLevel, 0.5F);
    EXPECT_FLOAT_EQ(partial.value().meanLevel, 0.5F);

    const auto final = detector.pollUtterance();
    ASSERT_TRUE(final.has_value());
    EXPECT_TRUE(final.value().isFinal);
    EXPECT_EQ(final.value().id, partial.value().id);
    EXPECT_EQ(final.value().text, "final sentence");

    EXPECT_FALSE(detector.pollUtterance().has_value());
}

TEST_F(
    TestSpeechToTextDetector, EachFinalStartsANewUtterance
)
{
    speech_to_text_test::VoskFake::setWaveformResult(1);
    speech_to_text_test::VoskFake::setFinalResult(
        R"({"result": [{"conf": 0.9, "end": 0.04, "start": 0.01, "word": "feu"}], "text": "feu"})"
    );
    speech_to_text_test::VoskFake::setFinalizedResult(R"({"text": ""})");
    auto audioSource =
        std::make_unique<WavAudioSource>(std::vector<int16_t>(AudioCapture::framesPerBuffer * 2));
    auto* audio = audioSource.get();
    SpeechToTextDetector detector(modelPath_, std::move(audioSource));
    detector.setEndpointer({.endSilenceSeconds = 0.05F});

    detector.toggle(true);
    ASSERT_TRUE(audio->waitUntilDrained());
    detector.toggle(false);

    const auto first = detector.pollUtterance();
    const auto second = detector.pollUtterance();
    ASSERT_TRUE(first.has_value());
    ASSERT_TRUE(second.has_value());
    EXPECT_TRUE(first.value().isFinal);
    EXPECT_EQ(second.value().id, first.value().id + 1);
    ASSERT_EQ(first.value().words.size(), 1U);
    EXPECT_FLOAT_EQ(first.value().words.at(0).confidence, 0.9F);
    EXPECT_FALSE(detector.pollUtterance().has_value());
}

TEST_F(
    TestSpeechToTextDetector, SilentFinalsAreNotQueued
)
{
    speech_to_text_test::VoskFake::setPartialResult(R"({"partial": ""})");
    speech_to_text_test::VoskFake::setFinalizedResult(R"({"text": ""})");
    SpeechToTextDetector detector(
        modelPath_,
        std::make_unique<WavAudioSource>(std::vector<int16_t>(AudioCapture::framesPerBuffer))
    );

    detector.toggle(true);
    detector.toggle(false);

    EXPECT_FALSE(detector.pollUtterance().has_value());
}

TEST_F(
    TestSpeechToTextDetector, ModelSwapClearsQueuedUtterancesAndKeepsTheEndpointer
)
{
    auto audioSource =
        std::make_unique<WavAudioSource>(std::vector<int16_t>(AudioCapture::framesPerBuffer * 3));
    auto* audio = audioSource.get();
    SpeechToTextDetector detector(modelPath_, std::move(audioSource));
    detector.setEndpointer({.endSilenceSeconds = 1.0F});
    detector.toggle(true);
    ASSERT_TRUE(audio->waitUntilDrained());
    detector.toggle(false);
    ASSERT_TRUE(detector.pollUtterance().has_value());

    EXPECT_TRUE(detector.setModel("other-model"));
    EXPECT_FALSE(detector.pollUtterance().has_value());

    speech_to_text_test::VoskFake::setWaveformResult(1);
    speech_to_text_test::VoskFake::setFinalResult(
        R"({"text": "feu", "result": [{"word": "feu", "start": 0.0, "end": 0.05}]})"
    );
    detector.toggle(true);
    ASSERT_TRUE(audio->waitUntilDrained());
    const auto held = detector.pollUtterance();
    detector.toggle(false);

    ASSERT_TRUE(held.has_value());
    EXPECT_FALSE(held.value().isFinal);
    EXPECT_EQ(held.value().text, "feu");
}

} // namespace
