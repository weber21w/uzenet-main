#!/bin/bash
set -e

echo "=== Uzenet Installer ==="
echo "[*] Updating package lists..."
sudo apt update

echo "[*] Installing bootstrap packages (full dependencies follow the clone)..."
sudo apt install -y git ca-certificates

echo "[*] Cloning Uzenet repository..."
git clone "${UZENET_REPO_URL:-https://github.com/weber21w/uzenet-server}" /opt/uzenet-master
cd /opt/uzenet-master

echo "[*] Converting all files to Unix line endings..."
bash ./fix-line-endings.sh

echo "[*] Making everything..."
chmod +x make-all.sh
bash ./make-all.sh --install-deps

echo "[✓] Uzenet sources built successfully in /opt/uzenet-master"

