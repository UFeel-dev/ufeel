# UFeel Library

[![Discord](https://dcbadge.limes.pink/api/server/https://discord.gg/TxYTDXMJkM)](https://discord.gg/TxYTDXMJkM) [![Discord](https://img.shields.io/discord/1461581735631523900.svg)](https://discord.gg/TxYTDXMJkM)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](./LICENSE)
![Unity](https://img.shields.io/badge/Unity-%23000000.svg?logo=unity&logoColor=white)
![Linux](https://img.shields.io/badge/Linux-FCC624?logo=linux&logoColor=black)
![Windows](https://img.shields.io/badge/Windows-0078D6?logo=windows&logoColor=white)

![C++](https://img.shields.io/badge/c++-%2300599C.svg?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![C#](https://img.shields.io/badge/c%23-%23239120.svg?style=for-the-badge&logo=csharp&logoColor=white)
![Espressif](https://img.shields.io/badge/espressif-E7352C.svg?style=for-the-badge&logo=espressif&logoColor=white)

The **UFeel native library** provides emotion recognition, eye tracking, speech to text and heart rate sensing through a C ABI.

## Quick Start

### Clone (Linux and Windows)

Clone the repository with its submodules:

```bash
git clone --recurse-submodules https://github.com/UFeel-dev/ufeel
cd ufeel
```

In a clone made without `--recurse-submodules`, fetch the submodules:

```bash
git submodule update --init --recursive
```

The first build downloads OpenCV, TensorFlow Lite and Vosk into `.cache/` and compiles OpenCV and TensorFlow Lite. It needs network access and takes a few minutes on a recent 8-core machine, 15 to 25 minutes on 4 cores. Later builds reuse them.

### Linux

Needs Linux x86-64 and about 8 GB of free disk. Everything is built inside Docker, so the host only needs Git and Docker.

1. Install the host tools, then log out and back in so the `docker` group applies:

   ```bash
   sudo apt install git docker.io            # Ubuntu, Debian
   sudo dnf install git moby-engine          # Fedora
   sudo pacman -S --needed git docker        # Arch

   sudo systemctl enable --now docker
   sudo usermod -aG docker "$USER"
   ```

   On an X11 desktop, also install `xhost` (`x11-xserver-utils` on Ubuntu, `xorg-xhost` on Fedora and Arch), which lets the container open windows.

2. [Clone the repository](#clone-linux-and-windows).

3. Build the Docker image, once:

   ```bash
   docker build --pull -t ufeeldocker:latest docker/linux
   ```

4. Open a shell in the container (the repository is mounted at `/mnt`), then build and test:

   ```bash
   ./docker/linux/run.sh

   ./build.sh all    # in the container: builds the library into package/release
   ./build.sh test   # in the container: every test that needs no camera or microphone
   ```

5. Try every feature live with the camera and microphone, still in the container:

   ```bash
   ./build.sh test-harness
   ```

`package/release` then holds `libufeel_wrapper.so`, `include/ufeel.h`, `models/`, `dependencies/` and the licenses (`LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses/`). The container runs as root, so clean `build/`, `package/` and `.cache/` with `./build.sh clean` from inside it. Display, audio and GPU options are in the [Docker documentation](docker/linux/README.md).

The package also runs on the host. Outside the container, `./build.sh test-harness` and `./build.sh test-csharp` use the package built in Docker as is, without rebuilding it. The host then needs the .NET SDK 10.0 (CMake, Ninja and Clang 22 for `--adapter cpp`) and the libraries listed in [Requirements](#manual-build). Rebuild the package in the container after changing the sources.

For clang tooling (clangd, clang-tidy), generate the compilation database with `bear` from a clean `build/`: `bear -- ./build.sh all`.

On Windows, these steps also work in Docker Desktop with WSL 2.

### Windows

Needs Windows 10 or 11 x64 and about 4 GB of free disk, plus the build tools. Windows builds natively from Git Bash, with the same `build.sh` commands.

1. Install the [Windows requirements](#windows-1).
2. [Clone the repository](#clone-linux-and-windows) from Git Bash.
3. Build and try the library:

   ```bash
   ./build.sh all            # builds the library into package/release
   ./build.sh test           # every test that needs no camera or microphone
   ./build.sh test-harness   # C# harness, or --adapter cpp for the C++ one
   ```

`package/release` then holds `ufeel_wrapper.dll` next to the DLLs it needs, `lib/ufeel_wrapper.lib`, `include/ufeel.h`, `models/` and the licenses. The package needs the [Microsoft Visual C++ Redistributable](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist) 2015-2022 (x64) at runtime.

On Windows Pro, Enterprise or Education, the [Windows Docker image](docker/windows/README.md) builds the package without installing the build tools.

Sanitizers are Linux only.

## Requirements

`build-deps.sh` (run by `./build.sh`) builds every native dependency once into `.cache/deps`: cpr and PortAudio from the submodules, OpenCV and TensorFlow Lite from their release archives and, on Linux, libdbus. It downloads the official Vosk binaries. Every dependency is pinned to an exact version, and every archive is checked against its SHA-256.

### Linux

#### Docker build

- Docker >= 20.0
- Git

The [Dockerfile](docker/linux/Dockerfile) documents the build environment.

#### Manual build

Manual builds are supported but require compatible versions of all build tools.

- Linux x86-64
- GLIBC >= 2.35
- libstdc++ providing GLIBCXX_3.4.30
- ALSA and PulseAudio development libraries (`libasound2-dev`, `libpulse-dev`)
- .NET SDK 10.0
- X11 and OpenGL development libraries (C++ test harness)
- Clang >= 22.0
- CMake >= 3.24
- Ninja >= 1.13.2
- Meson >= 0.56 (builds the static D-Bus library)
- patchelf (also sets the soname of the official `libvosk.so`)
- clang-tidy >= 22.0
- clang-format >= 22.0
- IWYU >= 0.26
- act >= 0.2.97

The native package still relies on some operating-system libraries, including glibc, libstdc++, the ALSA and PulseAudio client libraries (`libasound.so.2`, `libpulse.so.0`, PipeWire provides the PulseAudio server) and other system dependencies. D-Bus is built in, Bluetooth heart rate only needs BlueZ running.

### Windows

- Windows 10 or 11 x64
- Visual Studio 2022 Build Tools with the MSVC v143 and Windows 11 SDK components
- LLVM >= 22.0 (`clang-cl`)
- CMake >= 3.24
- Ninja >= 1.13.2
- Git for Windows (Git Bash)
- .NET SDK 10.0

With winget, at the versions the CI uses:

```powershell
winget install --exact --id Git.Git
winget install --exact --id Kitware.CMake --version 3.31.6
winget install --exact --id LLVM.LLVM --version 22.1.8
winget install --exact --id Ninja-build.Ninja --version 1.13.2
winget install --exact --id Microsoft.DotNet.SDK.10
winget install --exact --id Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Then check that Git Bash finds `clang-cl`, `cmake`, `ninja` and `dotnet`. The LLVM installer does not add `C:\Program Files\LLVM\bin` to the `PATH`.

## Project Structure

```text
.
├── build.sh
├── Tools/            # Development tools
├── Library/          # Native sources
├── Wrapper/          # C++ wrapper
├── Adapters/         # Language adapters (C#, C++)
├── tests/            # Tests
├── 3rdparty/         # Submodules, header-only libraries and licenses of downloaded binaries
├── build/            # Configuration-specific generated build files
├── docker/           # Docker environment
└── docs/             # Feature documentation
```

## Build and Test

Linux and Windows:

```bash
./build.sh all                         # Configure, build, and package (Release)
./build.sh test                        # Run all automated tests
./build.sh test-unit                   # Run C++ unit tests
./build.sh test-integration            # Run C++ integration tests
./build.sh test-e2e                    # Run C++ end-to-end tests
./build.sh test-feature-matrix         # Test every feature configuration
./build.sh test-harness                # Build the interactive C# test harness
./build.sh test-harness --adapter cpp  # Build the interactive C++ test harness
./build.sh test-harness --video a.avi  # Play a video file instead of the camera
./build.sh test-csharp                 # Run the C# adapter tests on a packaged build
./build.sh coverage                    # Run native tests and generate coverage
```

Linux only:

```bash
./build.sh test-sanitizers             # Run the tests with AddressSanitizer and UBSan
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
- On Linux, `libufeel_wrapper.so` ships without debug info: it is in `.debug/libufeel_wrapper.so.debug`, which gdb loads automatically. Releases publish it as a separate `-debug` archive. `-DUFEEL_SPLIT_DEBUG_INFO=OFF` keeps it in the library.
- On Windows, the symbols of `ufeel_wrapper.dll` are in `.debug/ufeel_wrapper.pdb`, also published in the `-debug` archive. Copy it next to the DLL, or add `.debug` to the debugger symbol path. `-DUFEEL_SPLIT_DEBUG_INFO=OFF` builds no PDB.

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
| [Docker](docker/linux/README.md) | Docker setup instructions |
| [Emotions](docs/emotions.md) | Emotion pipeline, per-player emotion calibration, model files and how to update the model |
| [Eye tracking](docs/eye-tracking.md) | Eye-tracking pipeline, calibration, head-pose compensation, drift correction and accuracy |
| [Heart rate](docs/heart-rate.md) | Heart-rate sources: Bluetooth strap or watch, smartwatch app and sensor |
| [Testing](docs/testing.md) | Test levels, layout and rules |
| [Versioning](VERSIONING.md) | Semantic Versioning policy |
| [Security](SECURITY.md) | Vulnerability reporting |

## License

Apache 2.0 License - see [LICENSE](LICENSE).
