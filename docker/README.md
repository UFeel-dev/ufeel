# Docker

> [<- Back to README](../README.md)

The container has every build dependency installed.

1. Build the image from `docker/`:

```bash
cd docker
docker build --pull --no-cache -t ufeeldocker:latest .
cd ..
```

> [!NOTE]
> If pulling the `ubuntu` base image fails, your DNS may be the cause. Try another DNS server, such as Cloudflare's `1.1.1.1`.

The Dockerfile has two targets. The default one (`dev`, used above) contains everything: build toolchain, .NET SDK for the integration tests, Xvfb/X11/Wayland libraries, X11/OpenGL headers for the C++ test harness, coverage tools, clangd, lldb, and include-what-you-use 0.26 (built from source against clang 22, because Ubuntu 22.04 only ships 0.17). The `ci` target only contains what the CI needs to configure, build, and lint the native library, which makes it much smaller. It also ships [ccache](https://ccache.dev) and [ctcache](https://github.com/matus-chochlik/ctcache) (`clang-tidy-cache`), which the CI uses to reuse compilation and clang-tidy results between runs:

```bash
docker build --target ci -t ufeeldocker:ci .
```

2. Run the container from the repository root:

```bash
./docker/run.sh                                         # display and PulseAudio/PipeWire audio detected automatically
AUDIO_BACKEND=alsa ./docker/run.sh                      # alsa, pulse, pipewire or none
DISPLAY_MODE=wayland ./docker/run.sh                    # wayland, x11 or headless
DISPLAY_MODE=headless ./docker/run.sh ./build.sh all    # headless build
UFEEL_DOCKER_NETWORK=host ./docker/run.sh               # host networking
UFEEL_DOCKER_GPUS=all ./docker/run.sh                   # NVIDIA GPUs (needs the NVIDIA Container Toolkit)
```

On exit, files the container created in the repository are given back to the repository owner.
