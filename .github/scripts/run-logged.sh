#!/usr/bin/env bash

set -uo pipefail

title="$1"
shift

log="$(mktemp)"
"$@" 2>&1 | tee "$log"
status=${PIPESTATUS[0]}

if ((status != 0)); then
    printf '::error title=%s::%s\n' "$title" \
        "$(tail -n 40 "$log" | tr -d '\r' | sed 's/%/%25/g' | awk '{ printf "%s%%0A", $0 }')"
fi

rm -f "$log"
exit "$status"
