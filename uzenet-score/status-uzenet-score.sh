#!/usr/bin/env bash
set -euo pipefail
printf 'Service: '
if systemctl is-active --quiet uzenet-score.service; then echo active; else echo inactive; fi
printf 'Room socket: '
[[ -S /run/uzenet/room.sock ]] && echo present || echo missing
printf 'Database: '
[[ -f /var/lib/uzenet/accounts.db ]] && echo present || echo missing
