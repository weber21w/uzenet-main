#!/usr/bin/env bash
set -euo pipefail
systemctl disable --now uzenet-roms.service 2>/dev/null || true
rm -f /etc/systemd/system/uzenet-roms.service
rm -f /usr/local/bin/uzenet-roms-server /usr/local/bin/uzenet-roms-publish
systemctl daemon-reload
printf '%s\n' 'uzenet-roms removed; official ROM files/database were left intact.'
