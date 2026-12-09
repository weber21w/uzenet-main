#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-video"
BIN_DST="/usr/local/bin/uzenet-video"
UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}.service"
STATE_DIR="/var/lib/${SERVICE_NAME}"

if [[ "$(id -u)" != "0" ]]; then
	exec sudo -E bash "$0" "$@"
fi

systemctl disable --now "${SERVICE_NAME}.service" 2>/dev/null || true

rm -f "${UNIT_FILE}"
systemctl daemon-reload

rm -f "${BIN_DST}"

if [[ "${1:-}" == "--purge" ]]; then
	rm -rf "${STATE_DIR}"
fi

echo "Removed ${SERVICE_NAME}. Use --purge to remove ${STATE_DIR} too."
