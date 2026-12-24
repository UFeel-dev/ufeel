# Testing

> [<- Back to README](../README.md)

Automated tests use GoogleTest, and xUnit for the C# adapter. On Linux, run them inside the [Docker environment](../docker/linux/README.md). On Windows, run them from Git Bash. Sanitizers are Linux only.

| Level | Command | Location | Scope |
| --- | --- | --- | --- |
| Unit | `./build.sh test-unit` | [tests/unit/cpp](../tests/unit/cpp) | Library, Wrapper and C++ adapter classes in isolation. |
| Integration | `./build.sh test-integration` | [tests/integration](../tests/integration) | `DataProcessor` with real models on [fixtures](../tests/resources), wrapper tests, and a check that the built library exports every `ufeel_*` symbol and reports exactly the disabled features as unsupported. |
| E2E | `./build.sh test-e2e` | [tests/e2e](../tests/e2e) | Full C API flow with the real camera, microphone and heart-rate ports. |
| C# adapter | `./build.sh test-csharp` | [tests/unit/csharp](../tests/unit/csharp) | `UFeel.Core` against the packaged library. A [face image sequence](../tests/unit/csharp/UFeel.Core.Tests/TestEnvironment.cs) replaces the camera. Writes its coverage in `build/coverage-csharp`, with the same warning as `coverage`. Runs in CI. |
| Feature matrix | `./build.sh test-feature-matrix` | `package/matrix` | Builds and packages the library with every feature, then with each one alone, and runs the tests that need no device. Runs nightly. |
| Sanitizers | `./build.sh test-sanitizers` | `build/sanitizers` | The tests of `test` in a Debug build with AddressSanitizer, LeakSanitizer and UBSan. Leaks inside third-party libraries go in [lsan.supp](../tests/sanitizers/lsan.supp). Runs nightly. |
| All | `./build.sh test` | | Every test except the `hardware` group. Runs in CI on Linux and Windows. |
| Coverage | `./build.sh coverage` | `build/coverage` | The tests of `test` in a Debug build with a coverage report. Warns below 90% of lines or 80% of branches. The `Coverage` CI job shows the same warning on pull requests without failing them. |

## Hardware

Tests labelled `hardware` (the e2e tests) use the real camera, microphone and the fixed heart-rate ports `8000` and `9999`. Run them manually with `./build.sh test-e2e` or `ctest -L hardware`.

Every other test must pass without devices or network. On Linux, the library, integration and feature-loading test programs point `DBUS_SYSTEM_BUS_ADDRESS` and `PULSE_SERVER` at missing sockets ([NoSystemServices.cpp](../tests/unit/cpp/support/NoSystemServices.cpp)), so the default heart-rate and microphone sources never reach the services of the machine. Build `DataProcessor` with `DataProcessorDevices` to replace each device:

| Device | Test replacement |
| --- | --- |
| Camera | `frameReader`, for example `frameSequence()` from [Fixtures.hpp](../tests/unit/cpp/include/Library/TestSupport/Fixtures.hpp), or a `frameSource` of kind `VideoFile` or `External` |
| Microphone | `audioSource`, for example [WavAudioSource](../tests/unit/cpp/include/Library/SpeechToText/TestSupport/WavAudioSource.hpp) |
| Heart rate | `heartRateSources`, for example [HeartRateSourceFake](../tests/unit/cpp/include/Library/HeartRate/TestSupport/HeartRateSourceFake.hpp), or real sources on ephemeral ports (`WatchHeartRateSource(0)`, [LocalHttpServer](../tests/unit/cpp/include/Library/HeartRate/TestSupport/LocalHttpServer.hpp)) |
| Bluetooth heart rate | [FakeBluez](../tests/unit/cpp/include/Library/HeartRate/TestSupport/FakeBluez.hpp) on a [PrivateDbusBus](../tests/unit/cpp/include/Library/TestSupport/PrivateDbusBus.hpp) (needs `dbus-daemon`), with short `BleTimings` |
| PulseAudio device list | [PulseServer](../tests/unit/cpp/include/Library/SpeechToText/TestSupport/PulseServer.hpp), a `pulseaudio` with a null source and sink |
| Face landmarks | [SimulatedFace](../tests/unit/cpp/include/Library/EyeTracking/TestSupport/SimulatedFace.hpp), a 3D head and eyes looking at a screen, for `EyeTrackingDetector` |
| Clock | Pass a time point to `LatestReading`, `SpeechToTextDetector::process`, `EyeTrackingDetector::process`, `EmotionDetector::process` and both detectors' `setCalibrationTarget` instead of sleeping |

## Rules

- Unit tests mirror the source tree: `Library/src/X/Y.cpp` is tested in `tests/unit/cpp/Library/X/TestY.cpp`, `Wrapper/src/X.cpp` in `tests/unit/cpp/Wrapper/src/TestX.cpp`, and `Adapters/cpp/UFeel/src/X/Y.cpp` in `tests/unit/cpp/Adapters/cpp/X/TestY.cpp`. C++ adapter tests inject [ProcessorBackendFake](../tests/unit/cpp/include/Wrapper/support/ProcessorBackendFake.hpp) with `ufeel::Processor::adopt`.
- Integration and e2e C++ tests only build when every feature is enabled.
- Assert on the known answer of a fixture (a face, a blank frame, a spoken sentence, silence) instead of skipping.
- Test resources and their licenses: [tests/resources/README.md](../tests/resources/README.md).
- Add a regression test (usually unit or integration) for every bug the suite missed.

## Manual testing

`./build.sh test-harness` builds an interactive Avalonia app ([UFeel.TestHarness](../tests/test-harnesses/csharp/UFeel.TestHarness)) on top of the [C# adapter](../Adapters/csharp/UFeel.Core/README.md) to try every feature live. `--adapter cpp` builds its raylib version ([test-harnesses/cpp](../tests/test-harnesses/cpp)) on the [C++ adapter](../Adapters/cpp/UFeel/README.md). Both show the camera image next to eight tabs:

| Tab (key) | Contents |
| --- | --- |
| Devices (`1`) | Camera and resolution, microphone, speech language |
| Emotions (`2`) | Scores, valence and arousal, calibration, reset |
| Eye tracking (`3`) | Gaze, calibration, drift reset, head weight |
| Speech (`4`) | Transcript, vocabulary (phrases the model cannot recognize are listed) |
| Heart rate (`5`) | BPM, variability, watch pairing code |
| Hand tracking (`6`) | Skeleton, pointer, pinch, swipes, gesture, placement feedback |
| Body tracking (`7`) | Skeleton, arm angles, position, lean, placement feedback |
| Face recognition (`8`) | On or off, remember, forget, recognized person and similarity. Faces stay in memory |

`D` corrects the eye-tracking drift toward the mouse pointer and `Esc` cancels a calibration. The bottom bar shows the library version, the built-in features and the processing time of each feature. `--video PATH` plays an MJPEG `.avi` or an image sequence (`frame_%03d.png`) instead of the camera. For heart rate without hardware, use [Tools/](../Tools/TOOLS.md).
