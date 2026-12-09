#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-lichess"
UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}.service"
BIN_PATH="/usr/local/bin/uzenet-lichess"

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

echo "[${SERVICE_NAME}] Stopping/disabling..."
systemctl stop "${SERVICE_NAME}.service" 2>/dev/null || true
systemctl disable "${SERVICE_NAME}.service" 2>/dev/null || true

echo "[${SERVICE_NAME}] Removing systemd unit..."
rm -f "${UNIT_FILE}"
systemctl daemon-reload

echo "[${SERVICE_NAME}] Removing binary..."
rm -f "${BIN_PATH}"

echo "[${SERVICE_NAME}] Removed."
echo "Account records and encrypted Lichess tokens were preserved."
