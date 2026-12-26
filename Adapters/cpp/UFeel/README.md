# UFeel (C++ adapter)

C++20 binding for `libufeel_wrapper`, with the same components as the [C# adapter](../../csharp/UFeel.Core/README.md).

## Install

`./build.sh all --adapter cpp` packages this folder as `package/release/adapters/cpp/UFeel`, with the package of the platform in `package/release/adapters/cpp/linux` or `windows`. The release archive `ufeel-v<VERSION>-adapter-cpp-x86_64.zip` holds `adapters/cpp/` with every platform. In CMake:

```cmake
add_subdirectory(path/to/adapters/cpp/UFeel ufeel)
target_link_libraries(my_app PRIVATE ufeel::ufeel)
```

`ufeel::ufeel` brings the headers and `libufeel_wrapper` of the package of the platform next to `UFeel/` (`linux/` or `windows/`). Elsewhere, set `UFEEL_PACKAGE_DIR` to the package root. `-DUFEEL_CPP_PREBUILT=ON` links the adapter prebuilt in the package `lib/` instead of building it. It was built in Release with Clang 22 (libstdc++ on Linux, the dynamic MSVC runtime on Windows), so the project must use a compatible toolchain. At runtime, `libufeel_wrapper.so` must be loadable, with `dependencies/` next to it. On Windows, `ufeel_wrapper.dll` and the DLLs next to it must be in the executable directory or on `PATH`.

## Use

```cpp
#include "ufeel/UFeel.hpp"

ufeel::setLogHandler([](ufeel::LogLevel level, std::string_view message) { /* any thread */ }); // empty: stderr
const auto layout = ufeel::PackageLayout::fromRelease(releaseDirectory, ufeel::SpeechLanguage::English);
// or ufeel::PackageLayout::fromRoot(packageDirectory) for one package
ufeel::Processor processor(layout); // camera 0, throws with the reason
// or ufeel::FrameSource::videoFile("demo.avi"), ufeel::FrameSource::external() with session.submitFrame(frame)
const auto eyeTrackingProfiles = ufeel::EyeTrackingCalibrationProfileStore::createDefault();
const auto emotionProfiles = ufeel::EmotionCalibrationProfileStore::createDefault();
const ufeel::ProfileLoadResult eyeTrackingProfile = eyeTrackingProfiles.load(processor);
const ufeel::ProfileLoadResult emotionProfile = emotionProfiles.load(processor); // Invalid after a model update

ufeel::Session session(std::move(processor), {.onMicrophonesChanged = refreshMicrophoneList});
session.start();

session.demand().request(ufeel::DetectionType::Emotions); // each frame you read it (or demand().pin once)
std::optional<ufeel::Emotion> dominant = session.latest()->emotions.dominant();
std::optional<ufeel::Affect> affect = session.latest()->emotions.affect; // valence and arousal, -1..1
const bool cameraLost = session.latest()->frameStatus == ufeel::Status::CameraUnavailable; // reopened every second
const auto latency = ufeel::Clock::now() - session.latest()->emotionsTiming.capturedAt; // also processingTime

std::vector<ufeel::Camera> cameras = session.cameras().get(); // id, name, isInfrared
session.selectCamera({.id = cameras.at(0).id, .width = 1280, .height = 720, .format = ufeel::CameraFormat::Mjpg});
std::vector<ufeel::Microphone> microphones = session.microphones().get();
session.selectMicrophone(microphones.at(0).id); // "": default microphone
session.execute([](ufeel::Processor& processor) { return processor.setSpeechVocabulary({"turn on the light"}); });
session.setSpeechModel(layout.speechModelPathFor(ufeel::SpeechLanguage::French)); // false: cannot load, clears the vocabulary
session.setSpeechToTextEnabled(true);
session.execute([](ufeel::Processor& processor) { processor.setHeartRatePairingCode("4821"); }); // code entered in the watch app

ufeel::EyeTrackingCalibration eyeTrackingCalibration(session, eyeTrackingPresenter, &eyeTrackingProfiles);
eyeTrackingCalibration.start();
std::optional<ufeel::EyeTrackingCalibrationResult> eyeTracking = eyeTrackingCalibration.update(); // each frame, until it has a value

ufeel::EmotionCalibration emotionCalibration(session, emotionPresenter, &emotionProfiles);
emotionCalibration.start(); // the player acts each emotion for 8 s, about one minute
std::optional<ufeel::EmotionCalibrationResult> emotions = emotionCalibration.update(); // each frame, until it has a value
session.execute([](ufeel::Processor& processor) { processor.clearEmotionCalibration(); }); // back to the general model
const bool profileRemoved = emotionProfiles.remove(); // false when a profile file could not be deleted
```

## Components

| Type | Role |
| --- | --- |
| `Processor` | Native handle and results. Not thread-safe. Throws at creation when the library version is incompatible (`requiredNativeVersion`). |
| `FrameSource` | Camera, video file (played at its frame rate) or frames submitted to the session. |
| `Session` | Runs the processor on a thread: `latest()` snapshot, `execute()` commands. |
| `FeatureDemand` | Features that run: pinned, or requested in the last 2 s. |
| `FeatureScheduler` | Per-feature intervals. Hand and body tracking run on every frame, and emotions, eye tracking and face recognition share it. `setMode(PerformanceMode::Light)` runs the costly ones about half as often, for games that need the processor. |
| `EyeTrackingCalibration` | Guided eye-tracking calibration through an `EyeTrackingCalibrationPresenter`, advanced by `update()`. |
| `EmotionCalibration` | Guided per-player emotion calibration through an `EmotionCalibrationPresenter`, advanced by `update()`. |
| `EyeTrackingCalibrationProfileStore`, `EmotionCalibrationProfileStore` | Calibration profile files, shared with the C# adapter. |
| `PeopleStore` | File of the remembered people, shared with the C# adapter. |
| `PackageLayout` | Model paths and speech language of a package, or of the package of the platform in a release folder. |
| `RuleSet` | Condition to action rules, evaluated on the main thread. |
| `ufeel::text` | Display strings for results. |

## Rules

- Configure the processor (e.g. load the eye-tracking and emotion calibration profiles) before the session takes it, then reach it only through `session.execute`.
- Session futures complete on the session thread, so poll them with `wait_for(0s)`. They throw `std::future_error` if the session is destroyed first.
- `SessionOptions` callbacks run on the session thread and must not block or throw.
- Call `update()` of `EyeTrackingCalibration` and `EmotionCalibration` on the presenter's thread, run one at a time, and destroy them before the session.
