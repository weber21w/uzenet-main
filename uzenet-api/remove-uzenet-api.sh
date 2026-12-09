#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-api.service"
DEPLOY_API="/opt/uzenet/uzenet-api"

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

echo "Stopping/disabling $SERVICE_NAME ..."
systemctl stop "$SERVICE_NAME" 2>/dev/null || true
systemctl disable "$SERVICE_NAME" 2>/dev/null || true

echo "Removing systemd unit..."
rm -f "/etc/systemd/system/$SERVICE_NAME"
systemctl daemon-reload

echo "Removing deployed API directory: $DEPLOY_API"
rm -rf "$DEPLOY_API"

echo "Done."
echo "Note: user account 'uzenet' (if present) was not removed."
