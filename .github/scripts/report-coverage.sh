#!/usr/bin/env bash

set -euo pipefail

summary="$1"
subject="${2:-C++}"

{
    printf '\n| %s coverage | Measured | Target |\n| --- | --- | --- |\n' "$subject"
    while read -r name measured target; do
        printf '| %s | %s%% | %s%% |\n' "${name^}" "$measured" "$target"
    done <"$summary"
} >>"${GITHUB_STEP_SUMMARY:-/dev/null}"

while read -r name measured target; do
    if awk -v measured="$measured" -v target="$target" 'BEGIN { exit !(measured < target) }'; then
        printf '::warning title=Coverage below target::%s %s coverage is %s%%, below the %s%% target\n' \
            "$subject" "$name" "$measured" "$target"
    fi
done <"$summary"
