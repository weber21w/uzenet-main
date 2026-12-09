#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-irc"
EXEC_NAME="uzenet-irc-server"

UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}.service"
BIN_PATH="/usr/local/bin/${EXEC_NAME}"

RSYSLOG_CONF="/etc/rsyslog.d/${SERVICE_NAME}.conf"
LOGROTATE_CONF="/etc/logrotate.d/${SERVICE_NAME}"
LOG_FILE="/var/log/${SERVICE_NAME}.log"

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

echo "[${SERVICE_NAME}] Removing unit..."
rm -f "${UNIT_FILE}"
systemctl daemon-reload

echo "[${SERVICE_NAME}] Removing binary..."
rm -f "${BIN_PATH}"

echo "[${SERVICE_NAME}] Removing rsyslog/logrotate config..."
rm -f "${RSYSLOG_CONF}"
rm -f "${LOGROTATE_CONF}"
systemctl restart rsyslog 2>/dev/null || true

if [[ "${PURGE}" -eq 1 ]]; then
	echo "[${SERVICE_NAME}] Purging logs/state..."
	rm -rf "${STATE_DIR}"
	rm -f "${LOG_FILE}"*
fi

echo "[${SERVICE_NAME}] Removed."
echo "Note: uzenet user/group were not removed."
