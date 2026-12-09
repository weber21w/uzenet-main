#!/usr/bin/env bash
set -euo pipefail
if [[ "$(id -u)" != "0" ]]; then exec sudo bash "$0" "$@"; fi
systemctl disable --now uzenet-score.service 2>/dev/null || true
rm -f /etc/systemd/system/uzenet-score.service
rm -rf /opt/uzenet/uzenet-score
systemctl daemon-reload
echo "uzenet-score removed; high-score and Elo history in accounts.db were preserved"
