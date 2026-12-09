#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-api.service"

echo "Service enabled:"
systemctl is-enabled "$SERVICE_NAME" 2>/dev/null || true

echo
echo "Service active:"
systemctl is-active "$SERVICE_NAME" 2>/dev/null || true

echo
echo "systemctl status:"
systemctl status "$SERVICE_NAME" --no-pager || true

echo
echo "Recent logs:"
journalctl -u "$SERVICE_NAME" -n 60 --no-pager || true

echo
echo "Listening on 127.0.0.1:5000:"
if command -v ss >/dev/null 2>&1; then
	ss -ltnp 2>/dev/null | grep -E '(:5000\b)' || echo "Not listening on :5000"
else
	echo "ss not installed"
fi

echo
echo "Health check:"
echo "  curl -s http://127.0.0.1:5000/api/health"
