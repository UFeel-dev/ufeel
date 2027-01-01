#!/usr/bin/env bash

set -Eeuo pipefail

readonly DIRECTORY="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"
readonly ROOT_DIR="${DIRECTORY%/docker/linux}"
readonly RUNTIME_DIR="${XDG_RUNTIME_DIR:-}"

DISPLAY_MODE="${DISPLAY_MODE:-auto}"
AUDIO_BACKEND="${AUDIO_BACKEND:-auto}"

docker_args=(
    --rm
    --interactive
    --volume "$ROOT_DIR:/mnt"
    --workdir /mnt
    --network "${UFEEL_DOCKER_NETWORK:-host}"
)
declare -A device_groups=()
declare -A runtime_dirs=()
granted_x11_user=""

error()
{
    printf 'error: %s\n' "$*" >&2
    exit 1
}

cleanup()
{
    [[ -z "$granted_x11_user" ]] || xhost "-SI:localuser:$granted_x11_user" >/dev/null 2>&1 || true
}

add_group_of()
{
    local group
    group="$(stat -c %g -- "$1")"
    device_groups["$group"]=1
}

add_devices()
{
    local device
    for device in "$@"; do
        [[ -c "$device" ]] || continue
        docker_args+=(--device "$device")
        add_group_of "$device"
    done
}

mount_runtime_dir()
{
    [[ -z "${runtime_dirs[$1]:-}" ]] || return 0
    runtime_dirs["$1"]=1
    docker_args+=(--volume "$1:$1")
}

wayland_socket()
{
    case "${WAYLAND_DISPLAY:-}" in
        "") ;;
        /*) printf '%s' "$WAYLAND_DISPLAY" ;;
        *) printf '%s' "$RUNTIME_DIR/$WAYLAND_DISPLAY" ;;
    esac
}

has_wayland()
{
    [[ -S "$(wayland_socket)" ]]
}

has_x11()
{
    [[ -n "${DISPLAY:-}" && -d /tmp/.X11-unix ]]
}

use_wayland()
{
    has_wayland || error "no Wayland socket found"
    local socket directory
    socket="$(wayland_socket)"
    directory="$(dirname -- "$socket")"
    mount_runtime_dir "$directory"
    mount_runtime_dir "${RUNTIME_DIR:-$directory}"
    docker_args+=(--env WAYLAND_DISPLAY="$socket" --env XDG_RUNTIME_DIR="${RUNTIME_DIR:-$directory}")
    add_group_of "$socket"
}

use_x11()
{
    local user access
    user="$(id -un)"
    if ! has_x11 || ! access="$(xhost)"; then
        echo "X11 needs DISPLAY, /tmp/.X11-unix and xhost" >&2
        return 1
    fi
    if ! grep -qx "SI:localuser:$user" <<<"$access"; then
        xhost "+SI:localuser:$user" >/dev/null || return 1
        granted_x11_user="$user"
    fi
    docker_args+=(--env DISPLAY="$DISPLAY" --volume /tmp/.X11-unix:/tmp/.X11-unix:ro)
}

use_audio_socket()
{
    [[ -n "$RUNTIME_DIR" && -S "$RUNTIME_DIR/$1" ]] || error "no audio socket $1 in XDG_RUNTIME_DIR"
    mount_runtime_dir "$RUNTIME_DIR"
    docker_args+=(--env XDG_RUNTIME_DIR="$RUNTIME_DIR" --env "$2")
}

trap cleanup EXIT

case "$DISPLAY_MODE" in
    auto)
        if has_wayland; then
            use_wayland
        fi
        if has_x11; then
            use_x11 || has_wayland
        fi
        ;;
    wayland) use_wayland ;;
    x11) use_x11 ;;
    headless) ;;
    *) error "invalid DISPLAY_MODE: $DISPLAY_MODE" ;;
esac

if [[ "$AUDIO_BACKEND" == auto ]]; then
    AUDIO_BACKEND=alsa
    [[ ! -S "$RUNTIME_DIR/pulse/native" ]] || AUDIO_BACKEND=pulse
fi

case "$AUDIO_BACKEND" in
    alsa) add_devices /dev/snd/* ;;
    pulse) use_audio_socket pulse/native "PULSE_SERVER=unix:$RUNTIME_DIR/pulse/native" ;;
    pipewire) use_audio_socket pipewire-0 PIPEWIRE_REMOTE=pipewire-0 ;;
    none) ;;
    *) error "invalid AUDIO_BACKEND: $AUDIO_BACKEND" ;;
esac

add_devices /dev/video* /dev/media* /dev/v4l-subdev* /dev/dri/*
[[ "${UFEEL_USB_DEVICES:-0}" != 1 ]] || add_devices /dev/bus/usb/*/*
[[ -z "${UFEEL_DOCKER_GPUS:-}" ]] || docker_args+=(--gpus "$UFEEL_DOCKER_GPUS")
[[ ! -t 0 || ! -t 1 ]] || docker_args+=(--tty)

image="${UFEEL_DOCKER_IMAGE:-$("$DIRECTORY/image.sh" get dev)}"

docker run \
    "${docker_args[@]}" \
    --env UFEEL_DEVICE_GROUPS="${!device_groups[*]}" \
    --entrypoint /mnt/docker/linux/entrypoint.sh \
    "$image" \
    "$@"
