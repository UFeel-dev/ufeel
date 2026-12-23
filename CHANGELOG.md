# Changelog

> [<- Back to README](README.md)

## Unreleased

### Added

- **Hand tracking**: up to two hands tracked from the camera, each with its 21 landmarks, handedness, a screen pointer, finger curl, pinch, swipes, the 7 MediaPipe gestures and feedback telling the player where to move the hand (see [Hand tracking](docs/hand-tracking.md)). `ufeel_update_hand_tracking()` and `ufeel_get_hand_tracking_result()` read it, `ufeel_set_hand_tracking_max_hands()` and `ufeel_set_hand_tracking_pointer_area()` configure it. `UFEEL_ENABLE_HAND_TRACKING` leaves it out of the build.
- **Body tracking**: the 33 landmarks of one player, the direction and bend of each arm, the position and lean of the shoulders, and feedback telling the player where to stand (see [Body tracking](docs/body-tracking.md)). `ufeel_update_body_tracking()` and `ufeel_get_body_tracking_result()` read it. `UFEEL_ENABLE_BODY_TRACKING` leaves it out of the build.
- **Face recognition**: remembers the face of a person who asks for it, and recognizes them later (see [Face recognition](docs/face-recognition.md)). Emotions, eye tracking and body tracking then prefer that person when several are in view. `ufeel_begin_remembering_face()`, `ufeel_update_face_recognition()` and `ufeel_forget_person()` control it. `UFEEL_ENABLE_FACE_RECOGNITION` leaves it out of the build.
- **C# adapter**: `PeopleRecognition` gives each remembered person their own calibrations.
- **Eye tracking**: `ufeel_clear_eye_tracking_calibration()` returns to the uncalibrated gaze.
- **Adapters**: a light performance mode runs hand tracking, body tracking, emotions and face recognition about half as often, for games that need the processor.
- **Adapters**: hand tracking, body tracking and face recognition as detection types, with their results and timings in the session snapshot. `UFeelProcessor` and `ufeel::Processor` read and configure them.

### Changed

- **Eye tracking**: faster, TensorFlow Lite now runs with XNNPACK.
- **Eye tracking**: the calibration succeeds more often, and the calibrated gaze is steadier and more accurate. Saved calibrations no longer load, so each player calibrates once more.
- **Eye tracking**: after a calibration, `gazeX`/`gazeY` and the direction flags follow the position on the screen, so 1 is its edge.
- **Adapters**: eye tracking follows every camera frame, so quick blinks are seen. `PerformanceMode` `Light` now runs it half as often.
- **Emotions**: use at most 3 processor threads, which leaves more of the processor to the game. The limit applies to every OpenCV call of the process.
- **Camera and video**: pictures are decoded only when a feature or the host uses them.

### Fixed

- **Eye tracking**: without a calibration, a look held to the side drifts back to the center later.
- **Camera and video**: image sequences play at 30 pictures per second instead of 1.

### Internal

- **Docker**: the Linux image has NASM, so the package decodes camera pictures faster.
- **Tools**: `ufeel_gaze_recorder` and `ufeel_gaze_eval` measure the eye tracking on recorded players (see [Tools](Tools/TOOLS.md#gaze-evaluation)).
- **Library**: `Library/include/Inference` holds the model loader, detection decoding, crop and smoothing code shared by eye, hand and body tracking.

## [2.3.0]

### Added

- `ufeel_poll_speech_utterance()` queues each utterance as events. It sends partials while the player speaks, each with a new text, then one final. An event carries its utterance id and the microphone peak and mean levels. A final event also carries every word with its confidence and timing (`[unk]` for speech outside the vocabulary). Free it with `ufeel_free_speech_utterance()`.
- `ufeel_set_speech_endpointer()` sets how fast an utterance ends after the player stops speaking.
- `ufeel_is_speech_word_known()` tells whether the speech model can recognize a word.
- In the C# adapter: `UFeelSession.TryDequeueSpeechUtterance` returns the utterance events heard while speech-to-text is enabled, with `SetSpeechEndpointerAsync` and `IsSpeechWordKnownAsync`. `UFeelProcessor` has `PollSpeechUtterance`, `SetSpeechEndpointer` and `IsSpeechWordKnown`.
- `ufeel_speech_eval` replays WAV clips through the recognizer and prints the utterances as JSON lines (see [Tools](Tools/TOOLS.md)).
- The C# test harness logs the utterances with each word's confidence, and names the vocabulary words missing from the speech model.
- `UFeelPackageLayout.FromRelease` / `PackageLayout::fromRelease` use the package of the platform (`linux/`, `windows/` or `macos/`) in a folder holding one package per platform, such as an adapter folder.
- `UFeelPackageLayout.FromRoot` and `FromRelease` load the package library by its full path, so C# hosts no longer set a `DllImport` resolver.

### Changed

- `ufeel_set_speech_vocabulary()` no longer restarts the microphone capture.
- Vosk results are parsed as JSON, so a recognized text with escaped characters is no longer cut.
- The bundled speech models end an utterance after 0.2 s of silence (0.45 s or 0.7 s when unsure of the last words) instead of 0.5 s to 2 s. The library then waits for the endpointer's end silence, 0.5 s by default, and joins the speech that resumes before it.
- The package is installed in `package/release/linux` or `package/release/windows`, after the platform it is built on. `--adapter` installs each adapter in `package/release/adapters/<name>`, with the package of the platform in it, where the C++ adapter finds it without `UFEEL_PACKAGE_DIR`. The C++ adapter is also installed prebuilt (`-DUFEEL_CPP_PREBUILT=ON` links it), and the C# adapter compiled to `lib/UFeel.Core.dll`, which needs the .NET SDK.
- Releases publish one archive per platform (`ufeel-v<VERSION>-linux-x86_64.zip`, `-windows-x86_64.zip`), one holding every platform (`-linux-windows-x86_64.zip`) and one archive per adapter (`-adapter-cpp-x86_64.zip`, `-adapter-csharp-x86_64.zip`) holding its sources, its builds and the package of every platform. They all extract into the same `ufeel-v<VERSION>/` folder.
- The wrapper is built with debug info (`-g`, `/Z7`), so `.debug/` gives source lines and variables in the debugger. Each package ships it in `.debug/` instead of a separate `-debug` archive.

## [2.2.0]

### Added

- `ufeel_set_log_callback()`: the library messages go to the host instead of stderr. In the adapters: `UFeelLog.SetHandler` / `ufeel::setLogHandler`.
- `ufeel_get_create_error()`: why `ufeel_create()` returned NULL. The adapters put it in their creation exception.
- `UFEEL_STATUS_CAMERA_UNAVAILABLE`: the camera cannot be opened or stopped sending frames. It is reopened, at most once per second, so an unplugged or busy camera comes back without a restart. Adapter snapshots report it in `FrameStatus` / `frameStatus`, with the message "Camera unavailable, reconnecting".
- `ufeel_get_cameras_result()` lists the cameras with an id that stays the same across runs, without the metadata nodes, and marks the infrared ones and the camera of the frame source. `ufeel_select_camera()` switches to one of them without recreating the processor, with a requested size and format (MJPG for 720p on USB 2). In the adapters: `GetCameras` / `SelectCamera` (`SelectCameraAsync` on the session) and `cameras` / `selectCamera`.
- Heart rate from any paired Bluetooth LE strap or watch with the Heart Rate Service, through BlueZ. `ufeel_get_heart_rate_variability()` gives the RMSSD of its RR intervals, a stress signal. In the adapters: `HeartRateResult.VariabilityMilliseconds` / `variabilityMilliseconds`.
- `ufeel_set_speech_model()` swaps the speech model, e.g. to change the language, without recreating the processor. In the adapters: `SetSpeechModel` (`SetSpeechModelAsync` on the session) and `setSpeechModel`, with `SpeechModelPathFor` / `speechModelPathFor` on the package layout.
- `ufeel_set_heart_rate_pairing_code()`: watch packets are accepted only as `CODE:BPM` with this code, from the first watch that sends it. In the adapters: `SetHeartRatePairingCode` / `setHeartRatePairingCode`.
- Adapter snapshots time each feature: `EmotionsTiming`, `EyeTrackingTiming`, `SpeechToTextTiming` and `HeartRateTiming` hold the capture time of the result and its processing time.
- `./build.sh test-sanitizers`: the tests with AddressSanitizer and UBSan, run nightly.
- The package ships `LICENSE`, `THIRD_PARTY_NOTICES.md` and the third-party licenses in `licenses/`.
- The test harnesses outline the detected face on the camera image.
- The test harnesses are reorganized in tabs (keys `1` to `5`) and cover the camera choice and resolution, the speech language, the speech vocabulary, the eye-tracking drift reset and head weight, the heart-rate variability and pairing code, the library version and the processing times. `./build.sh test-harness --video PATH` plays a video file instead of the camera.
- Windows x64: `./build.sh` runs from Git Bash and packages `ufeel_wrapper.dll` with its DLLs and its symbols in `.debug/`. `setup-windows.ps1` installs the build tools. Every feature works on Windows, including the microphone change notifications and Bluetooth heart rate. Sanitizers stay Linux only.

### Changed

- The adapter sessions run each due feature separately, so one failing feature no longer drops the results of the others.
- Eye-tracking drift correction is local: a confirmed target corrects the estimates around it and leaves the rest of the screen alone. The whole screen is corrected once the confirmed targets span 0.4 of it on both axes.
- OpenCV and TensorFlow Lite are built from their release archives by `build-deps.sh`, and the official Vosk 0.3.45 binaries are downloaded, instead of prebuilt libraries stored in the repository. The Linux package now ships `libvosk.so` in `dependencies/`, and the licenses of the libraries TensorFlow Lite links in.

### Fixed

- A looped image sequence no longer logs an OpenCV warning each time it restarts.
- A video file no longer logs an OpenCV image-sequence error when it opens. A file that cannot be opened names the supported formats: MJPEG .avi videos and image sequences.
- The adapters' text helpers describe the eye-tracking, speech and heart-rate `UnsupportedFeature` statuses.
- `./build.sh test-harness` and `./build.sh test-csharp` run on the host again with a package built in Docker: they use it as is instead of failing on the build directory of the container. Other commands reconfigure a build directory created at another path.

## [2.1.0]

### Added

- `ufeel_correct_eye_tracking_drift()` and `ufeel_reset_eye_tracking_drift_correction()`: a target the player confirms corrects later eye-tracking estimates. In the adapters: `CorrectEyeTrackingDrift` / `correctEyeTrackingDrift`.
- The test harnesses correct the drift toward the mouse pointer with `D`.
- [Eye tracking](docs/eye-tracking.md) documentation.

### Changed

- **Breaking:** eye-tracking calibration profiles use version 7. Older profiles do not load: players recalibrate.
- Eye tracking compensates head rotation, position and distance with a geometric gaze model. In simulation, a 15° head turn after calibration moves the estimate by 0.05 screen widths instead of 0.63.
- Face landmarks are tracked from frame to frame and cropped upright: the face detector runs only when the face is lost, and landmarks hold under a head roll of 60°.
- A One Euro filter replaces the Kalman filter of the eye-tracking position.

### Fixed

- The face landmark model receives pixels in its trained 0..1 range.
- A frame with degenerate eye corners no longer makes the eye-tracking update fail with `UFEEL_STATUS_INTERNAL_ERROR`.

## [2.0.0]

### Added

- `ufeel_get_version()`. Both adapters refuse a library with another major version or an older minor version.
- Frame sources in `ufeel_create`: a camera index, a video file played at its frame rate (optionally looped), or external frames only.
- `ufeel_get_supported_features()`: the features a processor can run.
- `ufeel_set_speech_vocabulary()`: recognition restricted to a list of phrases.
- `ufeel_set_speech_clear_delay()`: how long a recognized text stays in the result (3 s by default).
- Emotion results carry every class's probability (`scores`) and the face box (`face`, normalized).
- `UFeelDetectionType` flags in `ufeel.h`.
- `ufeel_update_from_current_frame()`: processes the current frame without copying it.
- C# adapter tests (`./build.sh test-csharp`), run in CI, and a nightly feature matrix build.
- `--speech-language` packages only the chosen speech models.

### Changed

- **Breaking:** `ufeel_create` takes a `const UFeelFrameSource*` (NULL: camera 0).
- **Breaking:** status enums share values for shared names, and 0 is `INTERNAL_ERROR`. `UFEEL_GAZE_*` is renamed `UFEEL_EYE_TRACKING_*`.
- **Breaking:** `ufeel_get_*_result_from_frame` take a `const UFeelFrame*`.
- The speech model path of `ufeel_create` may be NULL: speech-to-text then reports `UFEEL_STATUS_UNSUPPORTED_FEATURE`.
- The adapter sessions read the supported features once instead of retrying each feature.
- The packaged `libufeel_wrapper.so` has no debug info (172 MB to 31 MB): it is in `.debug/` and in a separate release archive.

### Fixed

- One-shot `ufeel_get_*_result_from_frame` calls no longer change the live tracking state or record calibration samples.
- A throwing snapshot handler no longer stops the adapter session thread.
- The C# session stores each snapshot even without a `SnapshotPublished` handler.
