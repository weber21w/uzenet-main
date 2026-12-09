#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-site"
DEPLOY_SITE="/opt/uzenet/uzenet-site"

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

echo "[${SERVICE_NAME}] Removing deployed site..."
rm -rf "${DEPLOY_SITE}"

if [[ -f /etc/caddy/Caddyfile.bak ]]; then
	echo "[${SERVICE_NAME}] Restoring /etc/caddy/Caddyfile from backup..."
	cp -f /etc/caddy/Caddyfile.bak /etc/caddy/Caddyfile
fi

echo "[${SERVICE_NAME}] Reloading Caddy..."
systemctl reload caddy 2>/dev/null || systemctl restart caddy 2>/dev/null || true

echo "[${SERVICE_NAME}] Removed."
