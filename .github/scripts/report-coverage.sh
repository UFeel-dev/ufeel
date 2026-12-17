#!/usr/bin/env bash

set -euo pipefail

summary="$1"

{
    printf '| Coverage | Measured | Target |\n| --- | --- | --- |\n'
    while read -r name measured target; do
        printf '| %s | %s%% | %s%% |\n' "${name^}" "$measured" "$target"
    done <"$summary"
} >>"${GITHUB_STEP_SUMMARY:-/dev/null}"

while read -r name measured target; do
    if awk -v measured="$measured" -v target="$target" 'BEGIN { exit !(measured < target) }'; then
        printf '::warning title=Coverage below target::%s coverage is %s%%, below the %s%% target\n' \
            "${name^}" "$measured" "$target"
    fi
done <"$summary"
