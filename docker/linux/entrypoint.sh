#!/usr/bin/env bash

set -euo pipefail

(($#)) || set -- bash

uid="$(stat -c %u /mnt)"
gid="$(stat -c %g /mnt)"

# ! with rootless Docker the repository belongs to root in the container, which is the user on the host.
if ((uid == 0)); then
    exec "$@"
fi

add_group()
{
    getent group "$1" >/dev/null || groupadd --gid "$1" "host_$1"
}

add_group "$gid"
groups="$gid"
for group in ${UFEEL_DEVICE_GROUPS:-}; do
    add_group "$group"
    groups+=",$group"
done

getent passwd "$uid" >/dev/null ||
    useradd --no-log-init --create-home --shell /bin/bash --uid "$uid" --gid "$gid" ufeel
IFS=: read -r user _ _ _ _ home _ < <(getent passwd "$uid")

find /mnt -xdev -user 0 -exec chown --no-dereference "$uid:$gid" {} +
chown "$uid" /proc/$$/fd/{0,1,2} 2>/dev/null || true

exec setpriv --reuid "$uid" --regid "$gid" --groups "$groups" \
    env HOME="$home" USER="$user" LOGNAME="$user" "$@"
