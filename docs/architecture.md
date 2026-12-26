# Architecture

> [<- Back to README](../README.md)

UFeel is a native library with a C ABI, consumed from C++, C# and game engines.

```mermaid
flowchart TD
    Host["Host app (C++ / C# / Unity / Godot)"]
    Adapters["Adapters/ - language adapters<br/>(C# UFeel.Core, C++ UFeel)"]
    Wrapper["Wrapper/ - ufeel_wrapper<br/>(shared library)"]
    Library["Library/ - ufeel_detection_library<br/>(static library)"]
    Emotions["ufeel_feature_emotions<br/>(OpenCV DNN)"]
    EyeTracking["ufeel_feature_eye_tracking<br/>(TFLite)"]
    HandTracking["ufeel_feature_hand_tracking<br/>(TFLite)"]
    BodyTracking["ufeel_feature_body_tracking<br/>(TFLite)"]
    FaceRecognition["ufeel_feature_face_recognition<br/>(OpenCV)"]
    SpeechToText["ufeel_feature_speech_to_text<br/>(Vosk, PortAudio, PulseAudio)"]
    HeartRate["ufeel_feature_heart_rate<br/>(libcurl, libdbus or WinRT, UDP/HTTP/Bluetooth sources)"]

    Host -->|"ufeel.h (C ABI)"| Wrapper
    Host -.-> Adapters
    Adapters -->|"ufeel.h (C ABI)"| Wrapper
    Wrapper -->|DataProcessor| Library
    Library --> Emotions
    Library --> EyeTracking
    Library --> HandTracking
    Library --> BodyTracking
    Library --> FaceRecognition
    Library --> SpeechToText
    Library --> HeartRate
```

## Layers

| Layer | Path | Role |
| --- | --- | --- |
| Library | [Library/](../Library) | C++ detectors, orchestrated by [DataProcessor](../Library/include/DataProcessor.hpp). One folder per domain under `include/` and `src/`. |
| Wrapper | [Wrapper/](../Wrapper) | C ABI over `DataProcessor`. Public header: [ufeel.h](../Wrapper/include/ufeel.h). Exports are restricted by [ufeel.map](../Wrapper/ufeel.map). Internals in `Wrapper/src/include/internal`. |
| Adapters | [Adapters/](../Adapters) | Language adapters over the C ABI: [C#](../Adapters/csharp/UFeel.Core/README.md), [C++](../Adapters/cpp/UFeel/README.md). |
| Models | [models/](../models) | Model files per domain, each with its license. Installed into the package. |
| 3rdparty | [3rdparty/](../3rdparty) | Submodules, header-only libraries and licenses of downloaded binaries. `build-deps.sh` builds or downloads the native dependencies into `.cache/deps`. See [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md). |

## Feature flags

Each domain (emotions, eye tracking, hand tracking, body tracking, face recognition, speech to text, heart rate) is toggled by a `UFEEL_ENABLE_*` CMake option, defined in [CMakeLists.txt](../CMakeLists.txt) and documented in the [README](../README.md#selecting-features). Rules:

- Guard domain code with `#if UFEEL_ENABLE_<DOMAIN>`.
- Targets that include `DataProcessor.hpp` link `ufeel_detection_library` or `ufeel_feature_flags`.
- The C ABI must keep every symbol and return `UFEEL_STATUS_UNSUPPORTED_FEATURE` for disabled domains.
- The package only ships the models and runtime libraries of enabled domains.

## Add a feature

1. Add the detector under `Library/include/<Domain>` and `Library/src/<Domain>`.
2. Expose it through `DataProcessor`, then through `ufeel.h` and `Wrapper/src/`. If it reads a device, add the device to `DataProcessorDevices` with the real device as default, so tests can replace it.
3. Add tests mirroring the source tree, see [Testing](testing.md).
4. Document it in `docs/` and link it from the README table.

## Add an adapter

1. Create `Adapters/<name>/` with the sources and a `CMakeLists.txt` that installs them to `adapters/<name>` in the `adapters` component, with `EXCLUDE_FROM_ALL`, and builds them, so a broken adapter fails the build. Install what is built for a platform to `adapters/<name>/<platform>`. `build.sh` installs that component next to the platform packages and links the package of the platform into `adapters/<name>/<platform>`.
2. It is packaged only on request, with `./build.sh all --adapter <name>` (`-DUFEEL_ADAPTERS=<name>;...`). Unknown names fail at configure time.
3. Add an interactive harness in `tests/test-harnesses/<name>`, run by `./build.sh test-harness --adapter <name>`.

## Output

`./build.sh all` builds in `build/` and installs the package to `package/release/<platform>` (or `package/debug/<platform>`), where `<platform>` is `linux` or `windows`. The package holds `libufeel_wrapper.so`, its debug info in `.debug/`, `include/ufeel.h`, `models/` and `dependencies/`. On Windows, `ufeel_wrapper.dll` sits next to the DLLs it loads, with its import library in `lib/` and its symbols in `.debug/ufeel_wrapper.pdb`. Requested adapters go to `package/release/adapters/<name>/` (or `package/debug/adapters/<name>/`), each with a hard-linked copy of the package of the platform in `<platform>/`, where it finds it. The C++ adapter adds its prebuilt library to `<platform>/lib/`, the C# adapter its assembly to `lib/`.
