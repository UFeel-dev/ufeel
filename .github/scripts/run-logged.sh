#!/usr/bin/env bash

set -uo pipefail

title="$1"
shift

log="$(mktemp)"
"$@" 2>&1 | tee "$log"
status=${PIPESTATUS[0]}

if ((status != 0)); then
    summary="$(grep -E ':[0-9]+:[0-9]+: (fatal )?error: ' "$log" | sort -u | head -n 20)"
    [[ -n "$summary" ]] || summary="$(tail -n 40 "$log")"
    printf '::error title=%s::%s\n' "$title" \
        "$(tr -d '\r' <<<"$summary" | sed 's/%/%25/g' | awk '{ printf "%s%%0A", $0 }')"
fi

rm -f "$log"
exit "$status"
