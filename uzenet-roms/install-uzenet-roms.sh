#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")"
make clean all
ROOM_UNIT=/etc/systemd/system/uzenet-room.service
RUN_USER=$(sed -n 's/^User=//p' "$ROOM_UNIT" | tail -n1); RUN_USER=${RUN_USER:-uzenet}
RUN_GROUP=$(sed -n 's/^Group=//p' "$ROOM_UNIT" | tail -n1); RUN_GROUP=${RUN_GROUP:-$(id -gn "$RUN_USER" 2>/dev/null || echo uzenet)}
install -d -o "$RUN_USER" -g "$RUN_GROUP" -m 0750 /var/lib/uzenet/roms /run/uzenet
install -m 0755 uzenet-roms-server /usr/local/bin/uzenet-roms-server
cat >/etc/systemd/system/uzenet-roms.service <<UNIT
[Unit]
Description=UzeNet official ROM updater sidecar
After=uzenet-room.service uzenet-api.service
Requires=uzenet-room.service
[Service]
Type=simple
User=$RUN_USER
Group=$RUN_GROUP
Environment=UZENET_DB_PATH=/var/lib/uzenet/accounts.db
Environment=UZENET_ROM_DIR=/var/lib/uzenet/roms
Environment=UZENET_ROMS_STATUS_PATH=/run/uzenet/roms-status.json
ExecStart=/usr/local/bin/uzenet-roms-server
Restart=always
RestartSec=2
[Install]
WantedBy=multi-user.target
UNIT
systemctl daemon-reload
systemctl enable --now uzenet-roms.service
