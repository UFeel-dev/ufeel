# Changelog

> [<- Back to README](README.md)

## [Unreleased]

### Added

- **Heart rate**: when a sensor that worked fails, the log gives the reason once, and once more when it comes back.

### Changed

- **Logs**: messages on stderr start with their UTC time, such as `2026-12-29T07:41:53.120Z [UFeel] warning: ...`. The log callback does not change.

### Fixed

- **Mixed updates**: a missing or invalid video frame no longer stops a requested heart rate or speech update. The call still returns the frame error.
- **Video input**: a missing video file now returns the usual creation error without extra OpenCV warnings on stderr.
- **Heart rate**: a watch packet with characters after the number, such as `72.5x`, is ignored instead of being read as 72.
- **Heart rate**: impossible values of a sensor or a Bluetooth device, outside 20 to 250 bpm, are ignored.

### Internal

- **Dependencies**: newer PortAudio.
- **Docker**: `docker/linux/run.sh` downloads the Linux image instead of needing a local build. The container runs as the owner of the repository, so `build/`, `package/` and `.cache/` no longer belong to root.
- **CI**: the Linux images are published to GHCR, and the pull request and nightly jobs use them.
- **Build**: an existing build folder follows an update of the dependencies instead of keeping the old OpenCV, and packaging stops when PortAudio is missing.

## [2.4.0] - 2026-12-27

### Breaking

- **Calibrations**: eye tracking and emotion profiles of older versions no longer load, so players calibrate both again.

### Added

- **Hand tracking**: up to two hands, with a screen pointer, pinches, swipes and gestures (see [Hand tracking](docs/hand-tracking.md)).
- **Body tracking**: the position and lean of the player and the direction of each arm (see [Body tracking](docs/body-tracking.md)).
- **Face recognition**: remembers the people who ask for it and recognizes them later, so each one keeps their own calibrations (see [Face recognition](docs/face-recognition.md)).
- **Emotions**: the valence and arousal of the face, from -1 to 1 (see [Emotions](docs/emotions.md#valence-and-arousal)).
- **Eye tracking**: `ufeel_clear_eye_tracking_calibration()` returns to the uncalibrated gaze.
- **Heart rate**: `UFEEL_HEARTRATE_STATUS_WRONG_PAIRING_CODE` when a watch sends another pairing code.
- **Adapters**: a light performance mode leaves more of the processor to the game.
- **C# adapter**: a frame observer can let the camera rest with `NeedsFrames`.
- **Documentation**: a guide to [speech to text](docs/speech-to-text.md).

### Changed

- **Eye tracking**: faster, and it follows every camera frame, so quick blinks are seen.
- **Eye tracking**: the calibration succeeds more often, and the calibrated gaze is steadier and more accurate, also near the edges of the screen.
- **Eye tracking**: after a calibration, `gazeX`/`gazeY` and the direction flags follow the position on the screen, so 1 is its edge.
- **Emotions**: the emotion model is now for non-commercial use only, because of its training data (see [its license](models/Emotions/LICENSE.emotion_model)). It was listed as MIT.
- **Emotions**: leave more of the processor to the game. OpenCV now uses at most 3 threads in the whole process.
- **Camera and video**: pictures are decoded only when a feature or the host uses them.
- **Heart rate**: the sources open when the heart rate is read for the first time.
- **Heart rate**: a reading of the watch app is kept for 12 seconds, and another watch can take over after the same time.

### Fixed

- **Speech**: starts when a microphone is plugged in after speech was enabled, and works again after the microphone was lost or the sound server restarted.
- **Speech**: works when the host application uses a decimal comma.
- **Speech**: finds words of the vocabulary written with an accented capital, such as `Épée`.
- **Eye tracking**: without a calibration, a look held to the side drifts back to the center later.
- **Eye tracking**: a drift correction or a new head weight applies at once, even on a still picture.
- **Calibrations**: profiles load whatever number format the host application uses.
- **Heart rate**: a Bluetooth sensor connects again after the system bus of the computer restarted.
- **Heart rate**: a message from another program on the system bus can no longer crash the game or send a false reading.
- **Heart rate**: the watch app works once UDP port 9999 is free, without restarting the game.
- **Heart rate**: the dedicated sensor is read without the proxy of the computer, and its redirects are ignored.
- **Camera and video**: image sequences play at normal speed.
- **Camera and video**: a video whose path contains `%` opens.
- **Camera and video**: a video with an impossible frame rate plays at the usual speed.
- **Models**: an incomplete eye, hand or body tracking model file is refused with a message instead of crashing the game.
- **C API**: the emotion, eye tracking, speech and heart rate results tell when their feature is left out of the build, instead of being turned off or waiting for data.
- **Adapters**: reading speech or heart rate in a build without them gives a status instead of an exception.
- **C# adapter**: removing a rule with an unset `RuleKey` no longer removes the first rule.
- **C# adapter**: a rule that evaluates its own rule set throws an exception instead of crashing the game.
- **C# adapter**: `SubmitFrame` on a disposed session is ignored instead of throwing.
- **C# adapter**: disposing a session from one of its own events no longer freezes it.
- **C# adapter**: a calibration that cannot be written is reported as not saved instead of throwing.
- **C# adapter**: UFeel starts on a computer where the application data folder of the user does not exist yet.

### Internal

- **Dependencies**: libdbus 1.16.6 and the official nlohmann/json 3.12.0 headers.
- **License**: YuNet is listed as MIT.
- **Docker**: the Linux image has NASM, so the package decodes camera pictures faster.
- **Tools**: `ufeel_gaze_recorder` and `ufeel_gaze_eval` measure the eye tracking on recorded players (see [Tools](Tools/TOOLS.md#gaze-evaluation)).
- **CI**: the C# adapter tests run without audio or a system bus, and report their coverage.
- **Library**: eye, hand and body tracking share their model loading, cropping and smoothing code.

## [2.3.0] - 2026-12-08

Versions 2.1.0 and 2.2.0 were never published. Their changes are in this one.

### Breaking

- **Eye tracking**: older calibration profiles do not load, so players calibrate again.

### Added

- **Windows**: x64 build and package from Git Bash, with every feature. `setup-windows.ps1` installs the build tools.
- **Library**: `ufeel_set_log_callback()` sends the messages to the host instead of stderr, and `ufeel_get_create_error()` tells why `ufeel_create()` failed.
- **Camera**: the cameras can be listed and selected, with a requested size and format.
- **Camera**: an unplugged or busy camera is reopened without a restart, and reported as `UFEEL_STATUS_CAMERA_UNAVAILABLE`.
- **Heart rate**: any paired Bluetooth LE strap or watch, with the variability of its beats.
- **Heart rate**: a pairing code accepts only the watch that sends it.
- **Eye tracking**: `ufeel_correct_eye_tracking_drift()` corrects the gaze with a target the player confirms.
- **Speech**: `ufeel_poll_speech_utterance()` gives each utterance once, with the confidence and timing of its words.
- **Speech**: the end of an utterance and the speech model can be changed while running, and `ufeel_is_speech_word_known()` tells whether the model knows a word.
- **Adapters**: snapshots hold the capture time and the processing time of each feature.
- **Adapters**: `UFeelPackageLayout.FromRelease` and `PackageLayout::fromRelease` pick the package of the platform.
- **Package**: ships its license and the third-party ones.
- **Tools**: `ufeel_speech_eval` replays recorded clips through the speech recognizer (see [Tools](Tools/TOOLS.md#speech-evaluation)).
- **Test harness**: tabs that cover every setting, and `--video PATH` to play a video instead of the camera.

### Changed

- **Eye tracking**: the gaze follows the rotation, position and distance of the head, and is steadier.
- **Speech**: utterances end sooner, and a new vocabulary no longer restarts the microphone.
- **Adapters**: a failing feature no longer drops the results of the others.
- **C# adapter**: it loads the package library by itself, so hosts no longer set a `DllImport` resolver.
- **Package**: installed in `package/release/linux` or `package/release/windows`, and each adapter in `package/release/adapters/<name>`.
- **Releases**: one archive per platform, one for every platform and one per adapter. They all extract into the same folder.

### Fixed

- **Speech**: a recognized text with escaped characters is no longer cut.
- **Eye tracking**: eye corners too close together no longer make the update fail.
- **Video**: a file that cannot be opened names the supported formats.
- **Adapters**: the text helpers describe a feature left out of the build.

### Internal

- **Tests**: `./build.sh test-sanitizers` runs the tests with AddressSanitizer and UBSan every night.
- **Dependencies**: OpenCV and TensorFlow Lite are built from their release archives and Vosk is downloaded, instead of stored in the repository.

## [2.0.0] - 2026-11-30

### Breaking

- **Library**: `ufeel_create` takes a `const UFeelFrameSource*` (NULL for camera 0).
- **Library**: status enums share values for shared names, and 0 is `INTERNAL_ERROR`. `UFEEL_GAZE_*` is renamed `UFEEL_EYE_TRACKING_*`.
- **Library**: `ufeel_get_*_result_from_frame` take a `const UFeelFrame*`.

### Added

- **Library**: `ufeel_get_version()`. Both adapters refuse a library with another major version or an older minor version.
- **Library**: frame sources in `ufeel_create`, which are a camera index, a video file (optionally looped) or external frames only.
- **Library**: `ufeel_get_supported_features()` and the `UFeelDetectionType` flags tell what a processor can run.
- **Library**: `ufeel_update_from_current_frame()` processes the current frame without copying it.
- **Speech**: `ufeel_set_speech_vocabulary()` restricts the recognition to a list of phrases.
- **Speech**: `ufeel_set_speech_clear_delay()` sets how long a recognized text stays in the result, 3 s by default.
- **Emotions**: results carry the probability of every class (`scores`) and the face box (`face`).
- **Package**: `--speech-language` packages only the chosen speech models.

### Changed

- **Speech**: the speech model path of `ufeel_create` may be NULL. Speech to text then reports `UFEEL_STATUS_UNSUPPORTED_FEATURE`.
- **Package**: `libufeel_wrapper.so` ships without debug info, which is in `.debug/` and in a separate release archive.

### Fixed

- **Library**: one-shot `ufeel_get_*_result_from_frame` calls no longer change the live tracking state or record calibration samples.
- **Adapters**: a snapshot handler that throws no longer stops the session thread.
- **C# adapter**: the session stores each snapshot even without a `SnapshotPublished` handler.

### Internal

- **Tests**: the C# adapter tests (`./build.sh test-csharp`) run in CI, and the feature matrix every night.

## [1.2.0] - 2026-11-30

### Added

- **Emotions**: a calibration adapts the emotions to each player.
- **C++ adapter**: the same features as the C# one, with its own test harness.

### Changed

- **Emotions**: a more accurate model, which no longer needs LibTorch.

### Removed

- **Emotions**: contempt, which the model never reported.

## [1.1.0] - 2026-11-22

### Added

- **C# adapter**: `UFeel.Core` runs the library on a background thread for any .NET host.
- **Eye tracking**: blinks and gaze direction, without a calibration.
- **Speech**: the microphone can be chosen, and follows the default one of the system.

### Changed

- **Eye tracking**: the calibration is more reliable.

## [1.0.0] - 2026-11-13

### Added

- **Build**: each feature can be left out.
- **Package**: ships the libraries it needs.

### Internal

- **Tests**: unit, integration and end-to-end tests, run in CI with the static analysis.

## [0.1.0-alpha.1] - 2026-09-25

First version, with emotions, eye tracking, speech to text and heart rate through a C API.

[Unreleased]: https://github.com/UFeel-dev/ufeel/compare/v2.4.0...HEAD
[2.4.0]: https://github.com/UFeel-dev/ufeel/compare/v2.3.0...v2.4.0
[2.3.0]: https://github.com/UFeel-dev/ufeel/compare/v2.0.0...v2.3.0
[2.0.0]: https://github.com/UFeel-dev/ufeel/compare/v1.2.0...v2.0.0
[1.2.0]: https://github.com/UFeel-dev/ufeel/compare/v1.1.0...v1.2.0
[1.1.0]: https://github.com/UFeel-dev/ufeel/compare/v1.0.0...v1.1.0
[1.0.0]: https://github.com/UFeel-dev/ufeel/compare/v0.1.0-alpha.1...v1.0.0
[0.1.0-alpha.1]: https://github.com/UFeel-dev/ufeel/releases/tag/v0.1.0-alpha.1
