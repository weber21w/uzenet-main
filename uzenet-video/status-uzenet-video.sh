#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-video"
UNIT="${SERVICE_NAME}.service"
BIN="/usr/local/bin/uzenet-video"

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
echo "systemctl status:"
systemctl status "${UNIT}" --no-pager || true

echo
echo "Recent logs:"
journalctl -u "${UNIT}" -n 60 --no-pager || true
