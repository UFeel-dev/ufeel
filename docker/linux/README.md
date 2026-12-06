# Docker

> [<- Back to README](../../README.md)

The container has every build dependency installed.

1. Build the image from the repository root:

```bash
docker build --pull -t ufeeldocker:linux docker/linux
```

> [!NOTE]
> If pulling the `ubuntu` base image fails, your DNS may be the cause. Try another DNS server, such as Cloudflare's `1.1.1.1`.

The default target (`dev`) contains everything: build toolchain, .NET SDK, Xvfb/X11/Wayland libraries and X11/OpenGL headers for the test harnesses, coverage tools, clangd, lldb and include-what-you-use. The `ci` target only builds and lints the native library, with [ccache](https://ccache.dev) and [ctcache](https://github.com/matus-chochlik/ctcache):

```bash
docker build --target ci -t ufeeldocker:linux-ci docker/linux
```

2. Run the container from the repository root:

```bash
./docker/linux/run.sh                                         # display and PulseAudio/PipeWire audio detected automatically
AUDIO_BACKEND=alsa ./docker/linux/run.sh                      # alsa, pulse, pipewire or none
DISPLAY_MODE=wayland ./docker/linux/run.sh                    # wayland, x11 or headless
DISPLAY_MODE=headless ./docker/linux/run.sh ./build.sh all    # headless build
UFEEL_DOCKER_NETWORK=host ./docker/linux/run.sh               # host networking
UFEEL_DOCKER_GPUS=all ./docker/linux/run.sh                   # NVIDIA GPUs (needs the NVIDIA Container Toolkit)
```
