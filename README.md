# UFeel Library

[![Discord](https://dcbadge.limes.pink/api/server/https://discord.gg/TxYTDXMJkM)](https://discord.gg/TxYTDXMJkM) [![Discord](https://img.shields.io/discord/1461581735631523900.svg)](https://discord.gg/TxYTDXMJkM)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](./LICENSE)
![Unity](https://img.shields.io/badge/Unity-%23000000.svg?logo=unity&logoColor=white)
![Linux](https://img.shields.io/badge/Linux-FCC624?logo=linux&logoColor=black)
![Windows](https://img.shields.io/badge/Windows-0078D6?logo=windows&logoColor=white)

![C++](https://img.shields.io/badge/c++-%2300599C.svg?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![C#](https://img.shields.io/badge/c%23-%23239120.svg?style=for-the-badge&logo=csharp&logoColor=white)
![Espressif](https://img.shields.io/badge/espressif-E7352C.svg?style=for-the-badge&logo=espressif&logoColor=white)

The **UFeel native library** provides emotion recognition with valence and arousal, eye tracking, hand and body tracking, face recognition, speech to text and heart rate sensing through a C ABI.

It is meant for games and interactive software that react to the player. They read the results each frame through the C# or C++ adapter, or from any language with a C FFI. The [Unity package](https://github.com/UFeel-dev/ufeel-unity) and the [Godot addon](https://github.com/UFeel-dev/ufeel-godot) build on the C# adapter. The [Unity](https://github.com/UFeel-dev/ufeel-unity-game-hub) and [Godot](https://github.com/UFeel-dev/ufeel-godot-game-hub) game hubs are playable demos of every feature, and `./build.sh test-harness` shows the results live on the camera image.

It does not:

- send camera, microphone or sensor data off the machine (every model runs locally)
- run on macOS yet ([#79](https://github.com/UFeel-dev/ufeel/pull/79))
- give medical-grade measurements (see the [Disclaimer](DISCLAIMER.md))

## Requirements

**Linux with Docker** (recommended): Linux x86-64, Git and Docker >= 20.0. The [Dockerfile](docker/linux/Dockerfile) holds every build tool.

**Linux without Docker**:

- Linux x86-64 with GLIBC >= 2.35 and libstdc++ providing GLIBCXX_3.4.30, such as Debian 13 or Ubuntu 24.04
- Git
- Clang >= 22.0, as the commands `clang-22` and `clang++-22`
- CMake >= 3.24, Ninja >= 1.10, Meson >= 0.56, patchelf and pkg-config
- NASM (optional, faster camera pictures)
- ALSA and PulseAudio development libraries (`libasound2-dev`, `libpulse-dev`)
- .NET SDK 10.0, for `./build.sh test-csharp` and the C# test harness
- X11 and OpenGL development libraries, for the C++ test harness

**Windows**, installed by `setup-windows.ps1` (see the [Windows quick start](#windows)):

- Windows 10 or 11 x64
- Visual Studio 2022 Build Tools with the MSVC v143 and Windows 11 SDK components
- LLVM >= 22.0 (`clang-cl`)
- CMake >= 3.24 and Ninja >= 1.10
- Git for Windows (Git Bash)
- .NET SDK 10.0

**Running the package**: on Linux, glibc, libstdc++ and the ALSA and PulseAudio client libraries (`libasound.so.2`, `libpulse.so.0`, PipeWire provides the PulseAudio server), and BlueZ running for Bluetooth heart rate. On Windows, the [Microsoft Visual C++ Redistributable](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist) 2015-2022 (x64).

**Development tools**: `./build.sh lint`, `format` and `include-fix` need clang-tidy 22, clang-format 22 and IWYU >= 0.26, all in the Docker image. [`Tools/test-ci-with-act.sh`](Tools/TOOLS.md) needs act >= 0.2.97.

## Quick Start

### Clone

Clone the repository with its submodules:

```bash
git clone --recurse-submodules https://github.com/UFeel-dev/ufeel
cd ufeel
```

In a clone made without `--recurse-submodules`, fetch the submodules:

```bash
git submodule update --init --recursive
```

`./build.sh` builds the native dependencies itself, once, into `.cache/deps`. They are cpr and PortAudio from the submodules, OpenCV and TensorFlow Lite from their release archives and, on Linux, libdbus. It downloads the official Vosk binaries. Every dependency is pinned to an exact version and checked against its SHA-256. The first build needs network access and takes a few minutes on a recent 8-core machine, 15 to 25 minutes on 4 cores.

### Linux with Docker

Needs about 8 GB of free disk.

1. Install the host tools, then log out and back in so the `docker` group applies:

   ```bash
   sudo apt install git docker.io            # Ubuntu, Debian
   sudo dnf install git moby-engine          # Fedora
   sudo pacman -S --needed git docker        # Arch

   sudo systemctl enable --now docker
   sudo usermod -aG docker "$USER"
   ```

   On an X11 desktop, also install `xhost` (`x11-xserver-utils` on Ubuntu, `xorg-xhost` on Fedora and Arch), which lets the container open windows.

2. [Clone the repository](#clone).

3. Build the Docker image, once:

   ```bash
   docker build --pull -t ufeeldocker:linux docker/linux
   ```

4. Open a shell in the container (the repository is mounted at `/mnt`), then build and test:

   ```bash
   ./docker/linux/run.sh

   ./build.sh all    # in the container: builds the library into package/release/linux
   ./build.sh test   # in the container: every test that needs no camera or microphone
   ```

5. Try every feature live with the camera and microphone, still in the container:

   ```bash
   ./build.sh test-harness
   ```

The container runs as root, so clean `build/`, `package/` and `.cache/` with `./build.sh clean` from inside it. Display, audio and GPU options are in the [Docker documentation](docker/linux/README.md).

Outside the container, `./build.sh test-harness` and `./build.sh test-csharp` use the package built in Docker as is, without rebuilding it. The host then needs the .NET SDK 10.0, plus CMake, Ninja and Clang 22 for `--adapter cpp`, and the libraries to [run the package](#requirements). Rebuild the package in the container after changing the sources.

clangd reads `build/compile_commands.json`. After a build, link it with `ln -s release/compile_commands.json build/compile_commands.json`.

### Linux without Docker

On Debian 13 or Ubuntu 24.04, install the build tools and Clang 22 from [apt.llvm.org](https://apt.llvm.org), then [clone the repository](#clone) and build on the host:

```bash
sudo apt install git cmake ninja-build meson patchelf pkg-config libasound2-dev libpulse-dev wget lsb-release gnupg
sudo apt install software-properties-common   # Ubuntu only
wget https://apt.llvm.org/llvm.sh
sudo bash llvm.sh 22

./build.sh all
./build.sh test
```

`./build.sh test-csharp` and the C# harness also need the [.NET SDK 10.0](https://learn.microsoft.com/dotnet/core/install/linux). On other distributions, install the tools listed in [Requirements](#requirements).

### Windows

Needs about 10 GB of free disk for the build tools and 5 GB for the build. Windows builds natively from Git Bash, with the same `build.sh` commands. There is no Docker image for Windows, the [Docker notes](docker/windows/README.md) explain why.

1. Install Git from PowerShell:

   ```powershell
   winget install --exact --id Git.Git
   ```

2. Open a new PowerShell, [clone the repository](#clone), then run the setup script from the `ufeel` folder:

   ```powershell
   powershell -ExecutionPolicy Bypass -File .\setup-windows.ps1
   ```

   Accept the administrator prompts. It takes 10 to 20 minutes the first time and can be run again at any time. It keeps the tools that are already installed in a recent enough version. If it ends by asking to restart Windows, restart before the next step.

   | Tool | Version | Used for |
   | --- | --- | --- |
   | Git for Windows | latest | Git Bash, which runs `build.sh` |
   | LLVM | 22.1.8 | `clang-cl`, the compiler, and `lld-link`, the linker |
   | Visual Studio 2022 Build Tools | latest, with the C++ workload | the MSVC C++ standard library and the Windows SDK that `clang-cl` builds against |
   | CMake | 3.31.6 | configures the library and its dependencies |
   | Ninja | 1.13.2 | runs the build |
   | .NET SDK | 10 | `./build.sh test-csharp` and the C# test harness |

   The script also adds `C:\Program Files\LLVM\bin` and `C:\Program Files\CMake\bin` to your `PATH`, then checks that `clang-cl` builds a program. OpenCV, TensorFlow Lite, PortAudio, cpr and Vosk are not installed. `./build.sh` builds or downloads them into `.cache/deps` on the first build. Meson, which the Linux build uses for libdbus, is not needed on Windows.

3. Open a new Git Bash from the Start menu, go to the `ufeel` folder, then build and try the library:

   ```bash
   ./build.sh all            # builds the library into package/release/windows
   ./build.sh test           # every test that needs no camera or microphone
   ./build.sh test-harness   # C# harness, or --adapter cpp for the C++ one
   ```

## Use the package

`./build.sh all` installs the package in `package/release/linux` or `package/release/windows`, after the platform it runs on. Building on both from the same clone gives both folders side by side, like the release archives. Each folder is self-contained, so you can move or copy it into another project. Below, `path/to/package` is that folder.

It holds `include/ufeel.h` (the C API), `models/`, the licenses (`LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses/`), the debug info in `.debug/`, and the library:

- Linux: `libufeel_wrapper.so`, which loads its libraries from `dependencies/` next to it
- Windows: `ufeel_wrapper.dll` with the DLLs it loads next to it, and its import library `lib/ufeel_wrapper.lib`

Keep these files together. Then, depending on your language:

- **C**: include `include/ufeel.h`, link `libufeel_wrapper.so` or `lib/ufeel_wrapper.lib`, and pass the `models/` directory and a speech model from `models/SpeechToText/` to `ufeel_create()`.
- **C++**: build with `./build.sh all --adapter cpp`, which installs the adapter in `package/release/adapters/cpp`: the sources in `UFeel/`, and the package of the platform in `linux/` or `windows/` with the adapter prebuilt in its `lib/`. The release archive `ufeel-v<VERSION>-adapter-cpp-x86_64.zip` holds the same folder with every platform. In your CMake project:

  ```cmake
  add_subdirectory(path/to/adapters/cpp/UFeel ufeel)
  target_link_libraries(my_app PRIVATE ufeel::ufeel)
  ```

  On Windows, copy the package DLLs next to your executable. See the [C++ adapter](Adapters/cpp/UFeel/README.md).
- **C#**: build with `./build.sh all --adapter csharp` (it needs the .NET SDK), which installs the adapter in `package/release/adapters/csharp`: the sources in `UFeel.Core/`, the compiled `lib/UFeel.Core.dll`, and the package of the platform in `linux/` or `windows/`. The release archive `ufeel-v<VERSION>-adapter-csharp-x86_64.zip` holds the same folder with every platform. Add the sources to your project (`<Compile Include="path/to/adapters/csharp/UFeel.Core/**/*.cs" />`) or reference the DLL, then `UFeelPackageLayout.FromRelease("path/to/adapters/csharp")` picks the package of the platform and loads its library. See the [C# adapter](Adapters/csharp/UFeel.Core/README.md), which also covers Unity.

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
  -DUFEEL_ENABLE_HAND_TRACKING=OFF \
  -DUFEEL_ENABLE_BODY_TRACKING=OFF \
  -DUFEEL_ENABLE_FACE_RECOGNITION=OFF \
  -DUFEEL_ENABLE_SPEECH_TO_TEXT=OFF \
  -DUFEEL_ENABLE_HEART_RATE=OFF
./build.sh build
./build.sh package
```

The available options are `UFEEL_ENABLE_EMOTIONS`, `UFEEL_ENABLE_EYE_TRACKING`, `UFEEL_ENABLE_HAND_TRACKING`, `UFEEL_ENABLE_BODY_TRACKING`, `UFEEL_ENABLE_FACE_RECOGNITION`, `UFEEL_ENABLE_SPEECH_TO_TEXT`, and `UFEEL_ENABLE_HEART_RATE`. All default to `ON`. The package contains only the models and native runtime dependencies of the selected domains. The C ABI remains available for disabled domains and returns `UFEEL_STATUS_UNSUPPORTED_FEATURE` when a disabled domain is requested.

### Package size

- `./build.sh all --speech-language fr` packages only the French speech model (repeatable, e.g. `en-us`). All languages are packaged by default.
- On Linux, `libufeel_wrapper.so` ships without debug info. It is in `.debug/libufeel_wrapper.so.debug`, which gdb loads automatically. `-DUFEEL_SPLIT_DEBUG_INFO=OFF` builds no debug info.
- On Windows, the symbols of `ufeel_wrapper.dll` are in `.debug/ufeel_wrapper.pdb`. Copy it next to the DLL, or add `.debug` to the debugger symbol path. `-DUFEEL_SPLIT_DEBUG_INFO=OFF` builds no PDB.

## Project Structure

```text
.
├── build.sh
├── setup-windows.ps1 # Installs the Windows build tools
├── Tools/            # Development tools
├── Library/          # C++ detectors
├── Wrapper/          # C ABI (ufeel.h)
├── Adapters/         # Language adapters (C#, C++)
├── models/           # Model files and their licenses
├── tests/            # Tests
├── 3rdparty/         # Submodules, header-only libraries and licenses of downloaded binaries
├── build/            # Configuration-specific generated build files
├── cmake/            # CMake modules
├── docker/           # Docker environment
└── docs/             # Feature documentation
```

## Documentation

| Document | Description |
| --- | --- |
| [Contributing](CONTRIBUTING.md) | Contribution guidelines |
| [Governance](GOVERNANCE.md) | Maintainers, decision rules, releases, long-term maintenance |
| [Roadmap](ROADMAP.md) | Planned work and what is open to contributions |
| [Contributors](CONTRIBUTORS.md) | Team and external contributors |
| [Code of conduct](CODE_OF_CONDUCT.md) | Expected behavior |
| [Disclaimer](DISCLAIMER.md) | Limitations and prohibited use |
| [Architecture](docs/architecture.md) | Layers, feature flags, adapters, packaging |
| [Changelog](CHANGELOG.md) | Changes per version |
| [Docker](docker/linux/README.md) | Docker setup instructions |
| [Emotions](docs/emotions.md) | Emotions, valence and arousal, per-player calibration and how to update the model |
| [Eye tracking](docs/eye-tracking.md) | Eye-tracking pipeline, calibration, head-pose compensation, drift correction and accuracy |
| [Hand tracking](docs/hand-tracking.md) | Hand-tracking pipeline, pointer, pinch, swipes, gestures and placement feedback |
| [Body tracking](docs/body-tracking.md) | Body-tracking pipeline, arm angles, position and placement feedback |
| [Face recognition](docs/face-recognition.md) | Remembering a person, calibrations per person, privacy and limits |
| [Heart rate](docs/heart-rate.md) | Heart-rate sources: Bluetooth strap or watch, smartwatch app and sensor |
| [Testing](docs/testing.md) | Test levels, layout and rules |
| [Versioning](VERSIONING.md) | Semantic Versioning policy |
| [Security](SECURITY.md) | Vulnerability reporting |

## License

Apache 2.0 License - see [LICENSE](LICENSE).

The emotion model is for non-commercial use only - see [LICENSE.emotion_model](models/Emotions/LICENSE.emotion_model).
