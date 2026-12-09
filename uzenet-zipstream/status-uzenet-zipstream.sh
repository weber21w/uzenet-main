#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-zipstream"
UNIT="${SERVICE_NAME}.service"
BIN="/usr/local/bin/uzenet-zipstream-server"
LOG_FILE="/var/log/${SERVICE_NAME}.log"

echo "${SERVICE_NAME} status"

echo
echo "Enabled:"
systemctl is-enabled "${UNIT}" 2>/dev/null || true

echo
echo "Active:"
systemctl is-active "${UNIT}" 2>/dev/null || true

echo
echo "Binary:"
[[ -x "${BIN}" ]] && echo "present: ${BIN}" || echo "missing: ${BIN}"

echo
echo "Log file:"
[[ -f "${LOG_FILE}" ]] && echo "present: ${LOG_FILE}" || echo "missing: ${LOG_FILE}"

echo
echo "systemctl status:"
systemctl status "${UNIT}" --no-pager || true

echo
echo "Recent logs:"
journalctl -u "${UNIT}" -n 60 --no-pager || true
