#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-radio"
EXEC_NAME="uzenet-radio-server"

UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}.service"
BIN_PATH="/usr/local/bin/${EXEC_NAME}"
HEALTH_BIN="/usr/local/libexec/uzenet-radio-validate"
HEALTH_UNIT="/etc/systemd/system/${SERVICE_NAME}-health.service"
HEALTH_TIMER="/etc/systemd/system/${SERVICE_NAME}-health.timer"
CONFIG_DIR="/etc/uzenet-radio"
STATE_DIR="/var/lib/${SERVICE_NAME}"

PURGE=0
if [[ "${1-}" == "--purge" ]]; then
	PURGE=1
fi

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

echo "[${SERVICE_NAME}] Stopping/disabling..."
systemctl stop "${SERVICE_NAME}.service" 2>/dev/null || true
systemctl disable "${SERVICE_NAME}.service" 2>/dev/null || true
systemctl stop "${SERVICE_NAME}-health.timer" "${SERVICE_NAME}-health.service" 2>/dev/null || true
systemctl disable "${SERVICE_NAME}-health.timer" 2>/dev/null || true

echo "[${SERVICE_NAME}] Removing unit..."
rm -f "${UNIT_FILE}" "${HEALTH_UNIT}" "${HEALTH_TIMER}"
systemctl daemon-reload

echo "[${SERVICE_NAME}] Removing binary..."
rm -f "${BIN_PATH}" "${HEALTH_BIN}"

if [[ "${PURGE}" -eq 1 ]]; then
	echo "[${SERVICE_NAME}] Purging state..."
	rm -rf "${STATE_DIR}" "${CONFIG_DIR}"
fi

echo "[${SERVICE_NAME}] Removed."
