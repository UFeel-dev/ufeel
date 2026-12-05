# UFeel Library

[![Discord](https://dcbadge.limes.pink/api/server/https://discord.gg/TxYTDXMJkM)](https://discord.gg/TxYTDXMJkM) [![Discord](https://img.shields.io/discord/1461581735631523900.svg)](https://discord.gg/TxYTDXMJkM)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](./LICENSE)
![Unity](https://img.shields.io/badge/Unity-%23000000.svg?logo=unity&logoColor=white)
![Linux](https://img.shields.io/badge/Linux-FCC624?logo=linux&logoColor=black)

![C++](https://img.shields.io/badge/c++-%2300599C.svg?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![C#](https://img.shields.io/badge/c%23-%23239120.svg?style=for-the-badge&logo=csharp&logoColor=white)
![Espressif](https://img.shields.io/badge/espressif-E7352C.svg?style=for-the-badge&logo=espressif&logoColor=white)

The **UFeel native library** provides emotion recognition, eye tracking, speech to text and heart rate sensing through a C ABI.

## Quick Start

Needs Linux x86-64 and about 12 GB of free disk. Everything is built inside Docker, so the host only needs Git, Git LFS and Docker.

1. Install the host tools, then log out and back in so the `docker` group applies:

   ```bash
   sudo apt install git git-lfs docker.io            # Ubuntu, Debian
   sudo dnf install git git-lfs moby-engine          # Fedora
   sudo pacman -S --needed git git-lfs docker        # Arch

   sudo systemctl enable --now docker
   sudo usermod -aG docker "$USER"
   ```

   On an X11 desktop, also install `xhost` (`x11-xserver-utils` on Ubuntu, `xorg-xhost` on Fedora and Arch), which lets the container open windows.

2. Clone the repository with its submodules and Git LFS files (about 1.6 GB):

   ```bash
   git lfs install
   git clone https://github.com/UFeel-dev/ufeel
   cd ufeel
   git submodule update --init --recursive
   git lfs pull
   ```

3. Build the Docker image, once:

   ```bash
   docker build --pull -t ufeeldocker:latest docker
   ```

4. Open a shell in the container (the repository is mounted at `/mnt`), then build and test:

   ```bash
   ./docker/linux/run.sh # to run in a Linux environment
   ./docker/windows/run.sh # to run in Windows environment

   ./build.sh all    # in the container: builds the library into package/release
   ./build.sh test   # in the container: every test that needs no camera or microphone
   ```

5. Try every feature live with the camera and microphone, still in the container:

   ```bash
   ./build.sh test-harness
   ```

`package/release` then holds `libufeel_wrapper.so`, `include/ufeel.h`, `models/`, `dependencies/` and the licenses (`LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses/`). The container runs as root, so clean `build/`, `package/` and `.cache/` with `./build.sh clean` from inside it. Display, audio and GPU options are in the [Docker documentation](docker/README.md).

For clang tooling (clangd, clang-tidy), generate the compilation database with `bear` from a clean `build/`: `bear -- ./build.sh all`.

## Requirements

### Docker build

- Docker >= 20.0
- Git
- Git LFS >= 3.4.1

### Manual build

Manual builds are supported but require compatible versions of all third-party dependencies.

- Linux x86-64
- GLIBC >= 2.35
- libstdc++ providing GLIBCXX_3.4.30
- ALSA and PulseAudio development libraries (`libasound2-dev`, `libpulse-dev`)
- .NET SDK 10.0
- X11 and OpenGL development libraries (C++ test harness)
- Clang >= 22.0
- CMake >= 3.20
- Ninja >= 1.13.2
- Meson >= 0.56 (builds the static D-Bus library)
- Git LFS >= 3.4.1
- clang-tidy >= 22.0
- clang-format >= 22.0
- patchelf
- IWYU >= 0.26
- act  => 0.2.97

The native package still relies on some operating-system libraries, including glibc, libstdc++, the ALSA and PulseAudio client libraries (`libasound.so.2`, `libpulse.so.0`, PipeWire provides the PulseAudio server) and other system dependencies. D-Bus is built in, Bluetooth heart rate only needs BlueZ running.

The [Dockerfile](docker/Dockerfile) documents the build environment.

## Project Structure

```text
.
├── build.sh
├── Tools/            # Development tools
├── Library/          # Native sources
├── Wrapper/          # C++ wrapper
├── Adapters/         # Language adapters (C#, C++)
├── tests/            # Tests
├── 3rdparty/         # External dependencies
├── build/            # Configuration-specific generated build files
├── docker/           # Docker environment
└── docs/             # Feature documentation
```

## Build and Test

```bash
./build.sh all                         # Configure, build, and package (Release)
./build.sh test                        # Run all automated tests
./build.sh test-unit                   # Run C++ unit tests
./build.sh test-integration            # Run C++ integration tests
./build.sh test-e2e                    # Run C++ end-to-end tests
./build.sh test-harness                # Build the interactive C# test harness
./build.sh test-harness --adapter cpp  # Build the interactive C++ test harness
./build.sh test-harness --video a.avi  # Play a video file instead of the camera
./build.sh test-csharp                 # Run the C# adapter tests on a packaged build
./build.sh test-feature-matrix         # Test every feature configuration
./build.sh test-sanitizers             # Run the tests with AddressSanitizer and UBSan
./build.sh coverage                    # Run native tests and generate coverage
```

The complete command list is available with:

```bash
./build.sh --help
```

### Selecting features

The default build includes every detection domain. To produce a smaller library and package, disable any domain at configure time:

```bash
./build.sh configure \
  -DUFEEL_ENABLE_EMOTIONS=OFF \
  -DUFEEL_ENABLE_EYE_TRACKING=ON \
  -DUFEEL_ENABLE_SPEECH_TO_TEXT=OFF \
  -DUFEEL_ENABLE_HEART_RATE=OFF
./build.sh build
./build.sh package
```

The available options are `UFEEL_ENABLE_EMOTIONS`, `UFEEL_ENABLE_EYE_TRACKING`, `UFEEL_ENABLE_SPEECH_TO_TEXT`, and `UFEEL_ENABLE_HEART_RATE`. All default to `ON`. The package contains only the selected domain's models and native runtime dependencies. The C ABI remains available for disabled domains and returns `UFEEL_STATUS_UNSUPPORTED_FEATURE` when a disabled domain is requested.

### Package size

- `./build.sh all --speech-language fr` packages only the French speech model (repeatable, e.g. `en-us`). All languages are packaged by default.
- `libufeel_wrapper.so` ships without debug info: it is in `.debug/libufeel_wrapper.so.debug`, which gdb loads automatically. Releases publish it as a separate `-debug` archive. `-DUFEEL_SPLIT_DEBUG_INFO=OFF` keeps it in the library.

### Adapters

Language adapters are packaged only on request:

- `./build.sh all --adapter csharp` adds `package/release/adapters/csharp/UFeel.Core` ([C# adapter](Adapters/csharp/UFeel.Core/README.md)).
- `./build.sh all --adapter cpp` adds `package/release/adapters/cpp/UFeel` ([C++ adapter](Adapters/cpp/UFeel/README.md)).

## Documentation

| Document | Description |
| --- | --- |
| [Contributing](CONTRIBUTING.md) | Contribution guidelines |
| [Disclaimer](DISCLAIMER.md) | Limitations and prohibited use |
| [Architecture](docs/architecture.md) | Layers, feature flags, adapters, packaging |
| [Changelog](CHANGELOG.md) | Changes per version |
| [Docker](docker/README.md) | Docker setup instructions |
| [Emotions](docs/emotions.md) | Emotion pipeline, per-player emotion calibration, model files and how to update the model |
| [Eye tracking](docs/eye-tracking.md) | Eye-tracking pipeline, calibration, head-pose compensation, drift correction and accuracy |
| [Heart rate](docs/heart-rate.md) | Heart-rate sources: Bluetooth strap or watch, smartwatch app and sensor |
| [Testing](docs/testing.md) | Test levels, layout and rules |
| [Versioning](VERSIONING.md) | Semantic Versioning policy |
| [Security](SECURITY.md) | Vulnerability reporting |

## License

Apache 2.0 License - see [LICENSE](LICENSE).
