# Changelog

> [<- Back to README](README.md)

## Unreleased

### Breaking

- **Eye tracking**: calibration profiles use version 8. Older profiles do not load, so players calibrate again.
- **Emotions**: the model file is new, with the same emotions. Calibration profiles of the previous model do not load, so players calibrate again.

### Added

- **Hand tracking**: up to two hands tracked from the camera, each with its 21 landmarks, handedness, a screen pointer, finger curl, pinch, swipes, the 7 MediaPipe gestures and feedback telling the player where to move the hand (see [Hand tracking](docs/hand-tracking.md)). `ufeel_update_hand_tracking()` and `ufeel_get_hand_tracking_result()` read it, `ufeel_set_hand_tracking_max_hands()` and `ufeel_set_hand_tracking_pointer_area()` configure it. `UFEEL_ENABLE_HAND_TRACKING` leaves it out of the build.
- **Body tracking**: the 33 landmarks of one player, the direction and bend of each arm, the position and lean of the shoulders, and feedback telling the player where to stand (see [Body tracking](docs/body-tracking.md)). `ufeel_update_body_tracking()` and `ufeel_get_body_tracking_result()` read it. `UFEEL_ENABLE_BODY_TRACKING` leaves it out of the build.
- **Face recognition**: remembers the face of a person who asks for it, and recognizes them later (see [Face recognition](docs/face-recognition.md)). Emotions, eye tracking and body tracking then prefer that person when several are in view. `ufeel_begin_remembering_face()`, `ufeel_update_face_recognition()` and `ufeel_forget_person()` control it. `UFEEL_ENABLE_FACE_RECOGNITION` leaves it out of the build.
- **C# adapter**: `PeopleRecognition` gives each remembered person their own calibrations.
- **Emotions**: the valence and arousal of the face, from -1 to 1, in `UFeelEmotionsResult::affect` (see [Emotions](docs/emotions.md#valence-and-arousal)). The shipped model reads them from the face, and an emotion calibration adapts them to the player. In the adapters: `EmotionResult.Affect` / `affect`.
- **Eye tracking**: `ufeel_clear_eye_tracking_calibration()` returns to the uncalibrated gaze.
- **Adapters**: a light performance mode runs hand tracking, body tracking, eye tracking, emotions and face recognition about half as often, for games that need the processor.
- **Adapters**: hand tracking, body tracking and face recognition as detection types, with their results and timings in the session snapshot. `UFeelProcessor` and `ufeel::Processor` read and configure them.

### Changed

- **Eye tracking**: faster, TensorFlow Lite now runs with XNNPACK.
- **Eye tracking**: the calibration succeeds more often, and the calibrated gaze is steadier and more accurate.
- **Eye tracking**: after a calibration, `gazeX`/`gazeY` and the direction flags follow the position on the screen, so 1 is its edge.
- **Adapters**: eye tracking follows every camera frame, so quick blinks are seen.
- **Emotions**: the emotion model is now for non-commercial use only, because of its training data (see [its license](models/Emotions/LICENSE.emotion_model)). It was listed as MIT.
- **Emotions**: use at most 3 processor threads, which leaves more of the processor to the game. The limit applies to every OpenCV call of the process.
- **Camera and video**: pictures are decoded only when a feature or the host uses them.

### Fixed

- **Speech**: starts when a microphone is plugged in after speech was enabled, and works again after the microphone was lost or the sound server restarted.
- **Speech**: finds words of the vocabulary written with an accented capital, such as `Épée`.
- **Eye tracking**: without a calibration, a look held to the side drifts back to the center later.
- **Eye tracking**: a drift correction or a new head weight applies at once, even on a still picture.
- **Calibrations**: profiles load whatever number format the host application uses.
- **Heart rate**: a sensor value outside 20 to 250 bpm counts as no data.
- **Heart rate**: a Bluetooth sensor connects again after the system bus of the computer restarted.
- **Camera and video**: image sequences play at 30 pictures per second instead of 1.
- **Camera and video**: a video whose path contains `%` opens.
- **Models**: an incomplete eye, hand or body tracking model file is refused with a message instead of crashing the game.
- **C API**: the emotion, eye tracking, speech and heart rate results tell when their feature is left out of the build, instead of being turned off or waiting for data.
- **C# adapter**: removing a rule with an unset `RuleKey` no longer removes the first rule.
- **C# adapter**: a rule that evaluates its own rule set throws an exception instead of crashing the game.
- **C# adapter**: `SubmitFrame` on a disposed session is ignored instead of throwing.
- **C# adapter**: disposing a session from one of its own events no longer freezes it.
- **C# adapter**: a calibration that cannot be written is reported as not saved instead of throwing.
- **C# adapter**: UFeel starts on a computer where the application data folder of the user does not exist yet.

### Internal

- **Docker**: the Linux image has NASM, so the package decodes camera pictures faster.
- **Tools**: `ufeel_gaze_recorder` and `ufeel_gaze_eval` measure the eye tracking on recorded players (see [Tools](Tools/TOOLS.md#gaze-evaluation)).
- **CI**: the C# adapter tests run without audio or a system bus, and report their coverage.
- **Library**: `Library/include/Inference` holds the model loader, detection decoding, crop and smoothing code shared by eye, hand and body tracking.

## [2.3.0] - 2026-12-08

### Added

- **Speech**: `ufeel_poll_speech_utterance()` queues each utterance as events, partials while the player speaks, then one final. An event carries its utterance id and the microphone levels, and a final one every word with its confidence and timing. In the C# adapter: `TryDequeueSpeechUtterance` and `PollSpeechUtterance`.
- **Speech**: `ufeel_set_speech_endpointer()` sets how fast an utterance ends after the player stops speaking. In the C# adapter: `SetSpeechEndpointerAsync` and `SetSpeechEndpointer`.
- **Speech**: `ufeel_is_speech_word_known()` tells whether the speech model can recognize a word. In the C# adapter: `IsSpeechWordKnownAsync` and `IsSpeechWordKnown`.
- **Tools**: `ufeel_speech_eval` replays WAV clips through the recognizer and prints the utterances as JSON lines (see [Tools](Tools/TOOLS.md)).
- **Test harness**: the C# harness logs the utterances with the confidence of each word, and names the vocabulary words missing from the speech model.
- **Adapters**: `UFeelPackageLayout.FromRelease` / `PackageLayout::fromRelease` use the package of the platform in a folder holding one package per platform.

### Changed

- **Speech**: `ufeel_set_speech_vocabulary()` no longer restarts the microphone capture.
- **Speech**: the bundled models end an utterance sooner. The library then waits for the end silence of the endpointer, 0.5 s by default, and joins the speech that resumes before it.
- **Package**: installed in `package/release/linux` or `package/release/windows`, after the platform it is built on. `--adapter` installs each adapter in `package/release/adapters/<name>` with the package of the platform, the C++ one also prebuilt (`-DUFEEL_CPP_PREBUILT=ON` links it) and the C# one also compiled to `lib/UFeel.Core.dll`.
- **Package**: the debug info gives source lines and variables, and ships in `.debug/` instead of a separate archive.
- **Releases**: one archive per platform, one for every platform and one per adapter. They all extract into the same `ufeel-v<VERSION>/` folder.
- **C# adapter**: `UFeelPackageLayout` loads the package library by its full path, so hosts no longer set a `DllImport` resolver.

### Fixed

- **Speech**: a recognized text with escaped characters is no longer cut.

## [2.2.0]

### Added

- **Windows**: x64 build and package from Git Bash, with every feature. `setup-windows.ps1` installs the build tools.
- **Library**: `ufeel_set_log_callback()` sends the library messages to the host instead of stderr. In the adapters: `UFeelLog.SetHandler` / `ufeel::setLogHandler`.
- **Library**: `ufeel_get_create_error()` tells why `ufeel_create()` returned NULL. The adapters put it in their creation exception.
- **Camera**: an unplugged or busy camera is reopened without a restart, and reported as `UFEEL_STATUS_CAMERA_UNAVAILABLE`. In the adapter snapshots: `FrameStatus` / `frameStatus`.
- **Camera**: `ufeel_get_cameras_result()` lists the cameras with an id that stays the same across runs, and marks the infrared ones. `ufeel_select_camera()` switches to one of them, with a requested size and format. In the adapters: `GetCameras` / `cameras` and `SelectCamera` / `selectCamera`.
- **Heart rate**: any paired Bluetooth LE strap or watch with the Heart Rate Service. `ufeel_get_heart_rate_variability()` gives the variability of its beats, a stress signal. In the adapters: `HeartRateResult.VariabilityMilliseconds` / `variabilityMilliseconds`.
- **Heart rate**: `ufeel_set_heart_rate_pairing_code()` accepts only the packets of a watch that sends this code. In the adapters: `SetHeartRatePairingCode` / `setHeartRatePairingCode`.
- **Speech**: `ufeel_set_speech_model()` changes the speech model, for example its language, without recreating the processor. In the adapters: `SetSpeechModel` / `setSpeechModel`, with the model paths of the package layout.
- **Adapters**: snapshots hold the capture time and the processing time of each feature.
- **Test harness**: tabs (keys `1` to `5`) that cover every setting, an outline of the detected face, and `./build.sh test-harness --video PATH` to play a video file instead of the camera.
- **Package**: ships `LICENSE`, `THIRD_PARTY_NOTICES.md` and the third-party licenses in `licenses/`.

### Changed

- **Adapters**: a failing feature no longer drops the results of the others.
- **Eye tracking**: drift correction is local. A confirmed target corrects the estimates around it, and the whole screen only once the confirmed targets cover enough of it.
- **Package**: the Linux package ships `libvosk.so` in `dependencies/`.

### Fixed

- **Video**: a looped image sequence no longer logs a warning each time it restarts, and a video file no longer logs an error when it opens. A file that cannot be opened names the supported formats.
- **Adapters**: the text helpers describe the `UnsupportedFeature` statuses of eye tracking, speech and heart rate.
- **Build**: `test-harness` and `test-csharp` run on the host with a package built in Docker.

### Internal

- **Tests**: `./build.sh test-sanitizers` runs the tests with AddressSanitizer and UBSan every night.
- **Dependencies**: OpenCV and TensorFlow Lite are built from their release archives and Vosk is downloaded, instead of prebuilt libraries stored in the repository.

## [2.1.0]

### Breaking

- **Eye tracking**: calibration profiles use version 7. Older profiles do not load, so players calibrate again.

### Added

- **Eye tracking**: `ufeel_correct_eye_tracking_drift()` corrects later estimates with a target the player confirms, and `ufeel_reset_eye_tracking_drift_correction()` removes the correction. In the adapters: `CorrectEyeTrackingDrift` / `correctEyeTrackingDrift`. The test harnesses call it with `D`.

### Changed

- **Eye tracking**: the estimate compensates the rotation, position and distance of the head (see [Eye tracking](docs/eye-tracking.md#accuracy)).
- **Eye tracking**: landmarks are tracked from frame to frame and hold when the head is tilted. The face detector runs only when the face is lost.
- **Eye tracking**: a One Euro filter smooths the position instead of a Kalman filter.

### Fixed

- **Eye tracking**: the face landmark model receives pixels in the range it was trained with.
- **Eye tracking**: a frame with degenerate eye corners no longer makes the update fail.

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
