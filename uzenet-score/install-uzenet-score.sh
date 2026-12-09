#!/usr/bin/env bash
set -euo pipefail
if [[ "$(id -u)" != "0" ]]; then exec sudo bash "$0" "$@"; fi
DIR="$(cd -- "$(dirname -- "$0")" && pwd)"
id uzenet >/dev/null 2>&1 || { echo "uzenet user is missing; run install-uzenet-core.sh first" >&2; exit 1; }
install -d -o root -g root -m 0755 /opt/uzenet/uzenet-score
install -m 0755 "$DIR/server.py" /opt/uzenet/uzenet-score/server.py
install -m 0644 "$DIR/elo_core.py" "$DIR/highscore_core.py" "$DIR/protocol.py" /opt/uzenet/uzenet-score/
cat >/etc/systemd/system/uzenet-score.service <<'UNIT'
[Unit]
Description=UzeNet score/high-score/Elo sidecar
After=uzenet-room.service uzenet-api.service
Requires=uzenet-room.service uzenet-api.service

[Service]
Type=simple
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/uzenet-score
Environment=PYTHONUNBUFFERED=1
Environment=UZENET_DB_PATH=/var/lib/uzenet/accounts.db
Environment=UZENET_ROOM_SOCKET=/run/uzenet/room.sock
ExecStart=/usr/bin/python3 /opt/uzenet/uzenet-score/server.py
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
SyslogIdentifier=uzenet-score

[Install]
WantedBy=multi-user.target
UNIT
systemctl daemon-reload
systemctl enable uzenet-score.service
systemctl restart uzenet-score.service
systemctl is-active --quiet uzenet-score.service
echo "uzenet-score installed and active"
