#!/bin/bash
set -e
echo "[*] Removing uzenet-room-server..."

BIN=/usr/local/bin/uzenet-room-server
SERVICE=/etc/systemd/system/uzenet-room.service

# Stop and disable service
systemctl stop uzenet-room || true
systemctl disable uzenet-room || true
rm -f "$SERVICE"

# Remove binary
rm -f "$BIN"
rm -f /usr/local/bin/uzenet-queue-boot
rm -f /usr/local/lib/uzenet-boot/boot_install.py /usr/local/lib/uzenet-boot/unfs_fat.py /usr/local/lib/uzenet-boot/unfs_protocol.py
rm -f /usr/local/lib/uzenet-boot/request_install.py /usr/local/lib/uzenet-boot/queue_boot.py

# Reload systemd
systemctl daemon-reexec
systemctl daemon-reload

echo "[+] Removed uzenet-room-server."
