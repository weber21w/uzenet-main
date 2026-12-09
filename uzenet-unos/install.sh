#!/bin/sh
set -eu
if [ "$(id -u)" != 0 ]; then echo 'Run this installer with sudo.' >&2; exit 1; fi
cd "$(dirname "$0")"
# Match the actual Room socket group; do not grant unrelated group membership.
socket_group=$(stat -c %G /run/uzenet/room.sock)
if ! id uzenet-unos >/dev/null 2>&1; then
    useradd --system --no-create-home --shell /usr/sbin/nologin --gid "$socket_group" uzenet-unos
fi
install -d -m 0755 /usr/local/lib/uzenet-unos
install -m 0644 server.py desktop.py line_desktop.py symbos_backend.py geos128_backend.py /usr/local/lib/uzenet-unos/
install -d -m 0755 /usr/local/lib/uzenet-unos/symbos
install -m 0644 symbos/launch.py /usr/local/lib/uzenet-unos/symbos/
install -d -m 0755 /usr/local/lib/uzenet-unos/geos128
install -m 0644 geos128/disk.py /usr/local/lib/uzenet-unos/geos128/
sed "s/^Group=.*/Group=$socket_group/" uzenet-unos.service > /etc/systemd/system/uzenet-unos.service
systemctl daemon-reload
systemctl enable --now uzenet-unos.service
