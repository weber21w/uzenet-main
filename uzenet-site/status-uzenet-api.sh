#!/usr/bin/env bash
set -euo pipefail

echo "Caddy enabled:"
systemctl is-enabled caddy 2>/dev/null || true

echo
echo "Caddy active:"
systemctl is-active caddy 2>/dev/null || true

echo
echo "systemctl status caddy:"
systemctl status caddy --no-pager || true

echo
echo "Recent Caddy logs:"
journalctl -u caddy -n 80 --no-pager || true

echo
echo "Listening sockets (caddy):"
if command -v ss >/dev/null 2>&1; then
	ss -ltnp 2>/dev/null | grep -i caddy || echo "No listening sockets found for caddy"
else
	echo "ss not installed"
fi

echo
echo "Quick HTTP check (local):"
echo "  curl -I http://127.0.0.1/  (or https://YOUR_DOMAIN/)"
