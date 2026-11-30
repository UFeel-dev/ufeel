# Changelog

> [<- Back to README](README.md)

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
