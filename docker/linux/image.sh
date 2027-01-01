#!/usr/bin/env bash

set -euo pipefail

readonly DIRECTORY="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
readonly REPOSITORY="ghcr.io/ufeel-dev/ufeel-linux"

usage()
{
    cat <<'USAGE'
usage: image.sh <command> <target>

Prints the name of the image of a Dockerfile target (ci, ci-dotnet or dev).

Commands:
  name    Only print the name
  get     Use the local image, else pull it, else build it
  build   Build the image
USAGE
}

build()
{
    docker build --pull --target "$target" --tag "$image" - <"$DIRECTORY/Dockerfile" >&2
}

get()
{
    docker image inspect "$image" >/dev/null 2>&1 && return
    docker pull "$image" >&2 && return
    printf 'Cannot pull %s, building it\n' "$image" >&2
    build
}

command="${1:-}"
target="${2:-}"

if [[ ! "$command" =~ ^(name|get|build)$ || ! "$target" =~ ^(ci|ci-dotnet|dev)$ ]]; then
    usage >&2
    exit 1
fi

hash="$(sha256sum <"$DIRECTORY/Dockerfile" | cut -c1-16)"
image="$REPOSITORY:$target-$hash"

[[ "$command" == name ]] || "$command"
printf '%s\n' "$image"
