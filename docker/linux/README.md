# Docker

> [<- Back to README](../../README.md)

The container has every build dependency installed. Run it with:

```bash
./docker/linux/run.sh                                         # display and PulseAudio/PipeWire audio detected automatically
./docker/linux/run.sh ./build.sh test                         # one command instead of a shell
AUDIO_BACKEND=alsa ./docker/linux/run.sh                      # alsa, pulse, pipewire or none
DISPLAY_MODE=wayland ./docker/linux/run.sh                    # wayland, x11 or headless
DISPLAY_MODE=headless ./docker/linux/run.sh ./build.sh all    # headless build
UFEEL_DOCKER_NETWORK=bridge ./docker/linux/run.sh             # own network, the host one by default
UFEEL_DOCKER_GPUS=all ./docker/linux/run.sh                   # NVIDIA GPUs (needs the NVIDIA Container Toolkit)
UFEEL_USB_DEVICES=1 ./docker/linux/run.sh                     # USB devices
UFEEL_DOCKER_IMAGE=my-image ./docker/linux/run.sh             # another image
```

Commands run as the owner of the repository. For a root shell, use `docker exec -it -u 0 <container> bash` from another terminal.

## Images

`run.sh` uses the image published for your version of the [Dockerfile](Dockerfile), and builds it when there is none, such as after you change the Dockerfile.

| Target | Contents |
| --- | --- |
| `ci` | Tools to build and lint the native library, with [ccache](https://ccache.dev) and [ctcache](https://github.com/matus-chochlik/ctcache) |
| `ci-dotnet` | `ci` and the .NET SDK |
| `dev` (used by `run.sh`) | `ci-dotnet`, Xvfb/X11/Wayland libraries and X11/OpenGL headers for the test harnesses, coverage tools, clangd, lldb and include-what-you-use |

```bash
./docker/linux/image.sh get dev      # download the image, or build it when it is not published
./docker/linux/image.sh build dev    # build it
```

Each version of the Dockerfile has its own image. List them with `docker images ghcr.io/ufeel-dev/ufeel-linux` and remove the old ones with `docker rmi`.

> [!NOTE]
> If pulling an image fails, your DNS may be the cause. Try another DNS server, such as Cloudflare's `1.1.1.1`.

The [Docker images](../../.github/workflows/docker-images.yml) workflow publishes the images when the Dockerfile changes on `main`. Run it by hand from the Actions tab to update the packages inside them.
