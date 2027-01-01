# UFeel

[![Discord](https://dcbadge.limes.pink/api/server/https://discord.gg/TxYTDXMJkM)](https://discord.gg/TxYTDXMJkM) [![Discord](https://img.shields.io/discord/1461581735631523900.svg)](https://discord.gg/TxYTDXMJkM)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](LICENSE)
![Unity](https://img.shields.io/badge/Unity-%23000000.svg?logo=unity&logoColor=white)
![Godot](https://img.shields.io/badge/Godot-%23478CBF.svg?logo=godotengine&logoColor=white)
![Linux](https://img.shields.io/badge/Linux-FCC624?logo=linux&logoColor=black)
![Windows](https://img.shields.io/badge/Windows-0078D6?logo=windows&logoColor=white)

![C++](https://img.shields.io/badge/c++-%2300599C.svg?style=for-the-badge&logo=c%2B%2B&logoColor=white)
![C#](https://img.shields.io/badge/c%23-%23239120.svg?style=for-the-badge&logo=csharp&logoColor=white)
![Espressif](https://img.shields.io/badge/espressif-E7352C.svg?style=for-the-badge&logo=espressif&logoColor=white)

UFeel is a native library that lets a game react to the player, using a webcam, a microphone and a heart-rate sensor.

![Fireflies, with the tracked hand catching a firefly](docs/assets/fireflies.png)

*In Fireflies, one of the [demo games](https://github.com/UFeel-dev/ufeel-godot-game-hub), you pinch the fireflies to catch them.*

UFeel gives your game:

| Reading | What you get |
| --- | --- |
| [Emotions](docs/emotions.md) | 7 emotions, valence and arousal, with a calibration for each player |
| [Eye tracking](docs/eye-tracking.md) | Where the player looks on the screen, and blinks |
| [Hand tracking](docs/hand-tracking.md) | A pointer, pinches, swipes and gestures for two hands |
| [Body tracking](docs/body-tracking.md) | The position of the player and the direction of each arm |
| [Face recognition](docs/face-recognition.md) | Who is playing, among the people who asked to be remembered |
| [Speech to text](docs/speech-to-text.md) | What the player says, in French, English or German |
| [Heart rate](docs/heart-rate.md) | Beats per minute and variability, from a strap, a watch or a sensor |

Everything runs on the player's computer, and nothing is sent. UFeel runs on Linux and Windows. macOS support is [on hold](https://github.com/UFeel-dev/ufeel/pull/79). The readings are estimates, not medical data (see the [disclaimer](DISCLAIMER.md)).

## Where to start

- **In Unity**, install the [Unity package](https://github.com/UFeel-dev/ufeel-unity).
- **In Godot**, install the [Godot addon](https://github.com/UFeel-dev/ufeel-godot).
- **In C# or C++**, download the adapter archive of a [release](https://github.com/UFeel-dev/ufeel/releases), then follow [Use the package](#use-the-package).
- **To see it work**, play the [Unity](https://github.com/UFeel-dev/ufeel-unity-game-hub) or [Godot](https://github.com/UFeel-dev/ufeel-godot-game-hub) game hub.
- **To change the library**, build it as described below.

## Quick start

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

`./build.sh` builds the native dependencies itself, once, into `.cache/deps`. They are cpr and PortAudio from the submodules, OpenCV and TensorFlow Lite from their release archives and, on Linux, libdbus. It downloads the official Vosk binaries. Every archive it downloads is pinned to an exact version and checked against its SHA-256. The first build needs network access and takes a few minutes on a recent 8-core machine, 15 to 25 minutes on 4 cores.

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

3. Open a shell in the container (the repository is mounted at `/mnt`), then build and test. The first run downloads the image, about 900 MB:

   ```bash
   ./docker/linux/run.sh

   ./build.sh all    # in the container: builds the library into package/release/linux
   ./build.sh test   # in the container: every test that needs no camera or microphone
   ```

4. Try every feature live with the camera and microphone, still in the container:

   ```bash
   ./build.sh test-harness
   ```

Display, audio and GPU options are in the [Docker documentation](docker/linux/README.md).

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

Needs about 10 GB of free disk for the build tools and 5 GB for the build. Windows builds natively from Git Bash, with the same `build.sh` commands. There is no Docker image for Windows, see the [Docker notes](docker/windows/README.md).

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

   The script also adds `C:\Program Files\LLVM\bin` and `C:\Program Files\CMake\bin` to your `PATH`, then checks that `clang-cl` builds a program. OpenCV, TensorFlow Lite, PortAudio, cpr and Vosk are not installed, since `./build.sh` puts them in `.cache/deps` on the first build. Meson, which the Linux build uses for libdbus, is not needed on Windows.

3. Open a new Git Bash from the Start menu, go to the `ufeel` folder, then build and try the library:

   ```bash
   ./build.sh all            # builds the library into package/release/windows
   ./build.sh test           # every test that needs no camera or microphone
   ./build.sh test-harness   # C# harness, or --adapter cpp for the C++ one
   ```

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

## Use the package

A package is one folder, which you can move or copy as a whole:

- `include/ufeel.h`, the C API
- the library, `libufeel_wrapper.so` with `dependencies/` on Linux, or `ufeel_wrapper.dll` with its DLLs and `lib/ufeel_wrapper.lib` on Windows
- `models/`
- the licenses and, in `.debug/`, the debug info

`./build.sh all` writes it to `package/release/linux` or `package/release/windows`, after the platform it runs on. Building on both from the same clone gives both folders side by side. The [releases](https://github.com/UFeel-dev/ufeel/releases) hold the same folders.

| Language | How |
| --- | --- |
| C# | Follow the [C# adapter](Adapters/csharp/UFeel.Core/README.md) |
| C++ | Follow the [C++ adapter](Adapters/cpp/UFeel/README.md) |
| C, or any language that calls C | Include `ufeel.h`, link the library, and give `ufeel_create()` the `models/` folder and a speech model from `models/SpeechToText/` |

`./build.sh all --adapter csharp` or `--adapter cpp` also writes the adapter to `package/release/adapters/`. In a release, it is in `ufeel-v<VERSION>-adapter-csharp-x86_64.zip` or `ufeel-v<VERSION>-adapter-cpp-x86_64.zip`, with the packages of both platforms.

## Build and test

Linux and Windows:

```bash
./build.sh all                         # Configure, build, and package (Release)
./build.sh test                        # Every test that needs no device
./build.sh test-unit                   # C++ unit tests
./build.sh test-integration            # C++ integration tests
./build.sh test-e2e                    # C++ end-to-end tests, with a real camera and microphone
./build.sh test-csharp                 # C# adapter tests, on the package
./build.sh test-feature-matrix         # Every feature configuration
./build.sh test-harness                # Try every feature live, C# version
./build.sh test-harness --adapter cpp  # Same, C++ version
./build.sh test-harness --video a.avi  # Play a video instead of the camera
./build.sh coverage                    # Coverage of the native tests
./build.sh lint                        # Static analysis and formatting, --fix applies the fixes
```

Linux only:

```bash
./build.sh test-sanitizers             # Tests with AddressSanitizer and UBSan
```

The complete list is in `./build.sh --help`, and the test levels are described in [Testing](docs/testing.md).

### Selecting features

Every feature is built by default. Turn off the ones you do not need to get a smaller package:

```bash
./build.sh configure -DUFEEL_ENABLE_SPEECH_TO_TEXT=OFF -DUFEEL_ENABLE_HEART_RATE=OFF
./build.sh build
./build.sh package
```

The options are:

- `UFEEL_ENABLE_EMOTIONS`
- `UFEEL_ENABLE_EYE_TRACKING`
- `UFEEL_ENABLE_HAND_TRACKING`
- `UFEEL_ENABLE_BODY_TRACKING`
- `UFEEL_ENABLE_FACE_RECOGNITION`
- `UFEEL_ENABLE_SPEECH_TO_TEXT`
- `UFEEL_ENABLE_HEART_RATE`

The package then holds only the models and libraries of the features left. The C API keeps every function, and those of a missing feature report `UFEEL_STATUS_UNSUPPORTED_FEATURE`.

`./build.sh all --speech-language fr` packages only the French speech model. Repeat the option for more languages, such as `en-us`.

### Debug info

On Linux, gdb loads `.debug/libufeel_wrapper.so.debug` by itself. On Windows, copy `.debug/ufeel_wrapper.pdb` next to the DLL, or add `.debug` to the symbol path of the debugger. `-DUFEEL_SPLIT_DEBUG_INFO=OFF` builds none.

## Project structure

```text
.
|-- build.sh
|-- setup-windows.ps1 # Installs the Windows build tools
|-- Library/          # Native sources
|-- Wrapper/          # C API
|-- Adapters/         # Language adapters (C#, C++)
|-- models/           # Models of every feature
|-- tests/            # Tests and test harnesses
|-- docs/             # Feature documentation
|-- Tools/            # Development tools
|-- docker/           # Docker environment
|-- cmake/            # Build and packaging scripts
`-- 3rdparty/         # Submodules, header-only libraries and licenses of downloaded binaries
```

`build/`, `package/` and `.cache/` are created by the build.

## Documentation

| Document | Description |
| --- | --- |
| [Architecture](docs/architecture.md) | Layers, feature flags, adapters, packaging |
| [Emotions](docs/emotions.md) | Pipeline, valence and arousal, calibration, model files |
| [Eye tracking](docs/eye-tracking.md) | Pipeline, calibration, drift correction, accuracy |
| [Hand tracking](docs/hand-tracking.md) | Pipeline, gestures, pointer |
| [Body tracking](docs/body-tracking.md) | Pipeline, arm angles, position |
| [Face recognition](docs/face-recognition.md) | Remembered players and their calibrations |
| [Speech to text](docs/speech-to-text.md) | Languages, vocabulary, utterances |
| [Heart rate](docs/heart-rate.md) | Bluetooth strap or watch, smartwatch app, sensor |
| [C# adapter](Adapters/csharp/UFeel.Core/README.md), [C++ adapter](Adapters/cpp/UFeel/README.md) | Install and use |
| [Testing](docs/testing.md) | Test levels, layout and rules |
| [Tools](Tools/TOOLS.md) | Development tools |
| [Docker](docker/linux/README.md) | Docker setup and options |
| [Contributing](CONTRIBUTING.md) | Contribution guidelines |
| [Roadmap](ROADMAP.md) | Planned work and what is open to contributions |
| [Governance](GOVERNANCE.md) | Maintainers, decision rules, releases, long-term maintenance |
| [Contributors](CONTRIBUTORS.md) | Team and external contributors |
| [Code of conduct](CODE_OF_CONDUCT.md) | Expected behavior |
| [Versioning](VERSIONING.md) | Version numbers and publishing a release |
| [Changelog](CHANGELOG.md) | Changes per version |
| [Security](SECURITY.md) | Vulnerability reporting |
| [Disclaimer](DISCLAIMER.md) | Limitations and prohibited use |

## License

UFeel is under the [Apache 2.0 license](LICENSE). The emotion model is for non-commercial use only, under [its own license](models/Emotions/LICENSE.emotion_model). The licenses of the libraries it uses are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
