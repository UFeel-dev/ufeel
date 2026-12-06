# Docker

> [<- Back to README](../README.md)

## Overview

You can run this project in a docker container so all dependencies are already installed.

## Installation

1. Build the Docker image (the build command should be ran in the same directory as the Dockerfile)

```bash
cd docker/linux
docker build --pull --no-cache -t ufeeldocker:linux .
cd ../..
```

The Dockerfile has two targets. The default one (`dev`, used above) contains everything: build toolchain, .NET SDK for the integration tests, Xvfb/X11/Wayland libraries, X11/OpenGL headers for the C++ test harness, coverage tools, clangd, lldb, and include-what-you-use 0.26 (built from source against clang 22, because Ubuntu 22.04 only ships 0.17). The `ci` target only contains what the CI needs to configure, build, and lint the native library, which makes it much smaller. It also ships [ccache](https://ccache.dev) and [ctcache](https://github.com/matus-chochlik/ctcache) (`clang-tidy-cache`), which the CI uses to reuse compilation and clang-tidy results between runs:

```bash
docker build --target ci -t ufeeldocker:linux-ci .
```

2. Run the docker container from the root of the repository

```bash
./docker/linux/run.sh
```

## Running Script

Here are some options for the `run.sh` script:

### Automatic display detection, PulseAudio/PipeWire audio

./docker/linux/run.sh

### Force the audio backend (`alsa`, `pulse`, `pipewire`, `none`)

AUDIO_BACKEND=alsa ./docker/linux/run.sh

### Force Wayland

DISPLAY_MODE=wayland ./docker/linux/run.sh

### Force X11

DISPLAY_MODE=x11 ./docker/linux/run.sh

### Headless build

DISPLAY_MODE=headless ./docker/linux/run.sh ./build.sh all

### Use host networking

UFEEL_DOCKER_NETWORK=host ./docker/linux/run.sh

### Expose NVIDIA GPUs (requires NVIDIA Container Toolkit)

UFEEL_DOCKER_GPUS=all ./docker/linux/run.sh
