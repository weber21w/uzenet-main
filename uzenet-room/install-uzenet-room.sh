#!/bin/bash
set -e
echo "[*] Installing uzenet-room-server..."

BIN=uzenet-room-server
TARGET=/usr/local/bin/$BIN
SERVICE=/etc/systemd/system/uzenet-room.service

# Install binary
install -m 755 $BIN "$TARGET"
install -m 755 queue_boot.py /usr/local/bin/uzenet-queue-boot
install -d -m 755 /usr/local/lib/uzenet-boot
install -m 644 boot/*.py /usr/local/lib/uzenet-boot/
install -m 644 queue_boot.py /usr/local/lib/uzenet-boot/queue_boot.py
install -d -o nobody -g nogroup -m 0700 /var/lib/uzenet/boot
getent group uzenet-preferences >/dev/null || groupadd --system uzenet-preferences
install -d -o root -g uzenet-preferences -m 2770 /var/lib/uzenet/preferences

# Install systemd service
cat <<EOF > "$SERVICE"
[Unit]
Description=Uzenet Room Server
After=network.target

[Service]
ExecStart=$TARGET
EnvironmentFile=-/etc/uzenet/unfs.env
Restart=always
User=nobody
Group=nogroup
SupplementaryGroups=uzenet-preferences

[Install]
WantedBy=multi-user.target
EOF

# Update Certificate
./update-cert.sh

# Enable + start
systemctl daemon-reexec
systemctl daemon-reload
systemctl enable uzenet-room
systemctl restart uzenet-room

echo "[+] uzenet-room-server installed and running."
