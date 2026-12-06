#!/usr/bin/env bash

set -Eeuo pipefail

IMAGE="${UFEEL_DOCKER_IMAGE:-ufeeldocker:windows}"
MEMORY="${UFEEL_DOCKER_MEMORY:-8g}"
ROOT="$(cygpath -w "$PWD")"

RUN_ARGS=(-i)
[[ -t 0 && -t 1 ]] && RUN_ARGS+=(-t)

[[ $# -gt 0 ]] || set -- bash

MSYS_NO_PATHCONV=1 exec docker run --rm "${RUN_ARGS[@]}" \
    --cpu-count "$(nproc)" \
    --memory "$MEMORY" \
    -v "$ROOT:$ROOT" \
    -w "$ROOT" \
    "$IMAGE" "$@"
