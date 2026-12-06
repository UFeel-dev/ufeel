# Docker on Windows

> [<- Back to README](../../README.md)

## Overview

You can build the Windows package in a Windows container, so the host only needs Git for Windows and Docker Desktop. The image holds Visual Studio 2022 Build Tools (MSVC and the Windows SDK), LLVM 22.1.8, CMake 3.31.6, Ninja 1.13.2, Git for Windows and the .NET 10 SDK.

Windows containers need Hyper-V, so Windows 10 or 11 Pro, Enterprise or Education. Windows Home cannot run them: build natively instead, see the [README](../../README.md#windows). Docker Desktop must be switched to Windows containers (tray icon menu, **Switch to Windows containers**). The repository must be on the `C:` drive, the only drive of a Windows container.

## Installation

1. Build the Docker image from Git Bash, at the root of the repository

```bash
docker build -t ufeeldocker:windows docker/windows
```

2. Run the docker container from the root of the repository

```bash
./docker/windows/run.sh
```

## Running Script

Here are some options for the `run.sh` script:

### Build the package

./docker/windows/run.sh ./build.sh all

### Run the tests

./docker/windows/run.sh ./build.sh test

### Use another image

UFEEL_DOCKER_IMAGE=ufeeldocker:other ./docker/windows/run.sh

### Change the memory limit (8g by default)

UFEEL_DOCKER_MEMORY=16g ./docker/windows/run.sh

The repository is mounted at the same path in the container, so `.cache/deps` is shared with native builds. Run `./build.sh clean` when switching between native and container builds. The container has no access to the camera, the microphones or Bluetooth, so the hardware tests and the test harnesses do not run in it.
