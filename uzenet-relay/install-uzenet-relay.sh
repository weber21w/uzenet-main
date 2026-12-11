#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"
echo "==> Building uzenet-relay ..."
make clean
make
echo "==> Creating service account ..."
if ! id -u uzenet-relay >/dev/null 2>&1; then
	sudo useradd --system --home /var/lib/uzenet-relay --shell /usr/sbin/nologin uzenet-relay
fi
echo "==> Creating directories ..."
sudo mkdir -p /etc/uzenet-relay
sudo mkdir -p /var/lib/uzenet-relay
sudo chown -R uzenet-relay:uzenet-relay /var/lib/uzenet-relay
echo "==> Installing binary ..."
sudo install -m 0755 uzenet-relay /usr/local/bin/uzenet-relay
echo "==> Installing default config if missing ..."
if [ ! -f /etc/uzenet-relay/uzenet-relay.conf ]; then
	sudo install -m 0644 uzenet-relay.conf.example /etc/uzenet-relay/uzenet-relay.conf
fi
echo "==> Chat moderation files ..."
if [ ! -f /etc/uzenet-relay/chat-blocklist.txt ]; then
	printf '# Words refused in lobby chat messages and names, one per line (any case).\n# uzenet-relay re-reads this file when it changes.\n' | sudo tee /etc/uzenet-relay/chat-blocklist.txt >/dev/null
fi
if [ ! -f /etc/uzenet-relay/admin-token ]; then
	head -c 24 /dev/urandom | base64 | tr -d '/+=\n' | sudo tee /etc/uzenet-relay/admin-token >/dev/null
fi
sudo chown root:uzenet-relay /etc/uzenet-relay/admin-token
sudo chmod 0640 /etc/uzenet-relay/admin-token
sudo install -m 0755 uzenet-relay-admin.py /usr/local/bin/uzenet-relay-admin
echo "==> Installing systemd service ..."
sudo tee /etc/systemd/system/uzenet-relay.service >/dev/null <<'UNIT'
[Unit]
Description=UzeNet UDP relay / rendezvous service
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=uzenet-relay
Group=uzenet-relay
EnvironmentFile=-/etc/uzenet-relay/uzenet-relay.conf
# systemd has no ${VAR:-default}; the shell applies the defaults. The local
# WebSocket gateway carries many browsers from 127.0.0.1 and limits them itself.
ExecStart=/bin/sh -c 'exec /usr/local/bin/uzenet-relay --bind "$${UZENET_RELAY_BIND:-::}" --port "$${UZENET_RELAY_PORT:-43810}" --state-dir "$${UZENET_RELAY_STATE_DIR:-/var/lib/uzenet-relay}" --max-rooms-per-ip "$${UZENET_RELAY_MAX_ROOMS_PER_IP:-4}" --gateway 127.0.0.1 --gateway ::1 $$([ "$${UZENET_RELAY_VERBOSE:-0}" = 1 ] && echo --verbose) $$([ -f /etc/uzenet-relay/chat-blocklist.txt ] && echo --chat-blocklist /etc/uzenet-relay/chat-blocklist.txt) $$([ -f /etc/uzenet-relay/admin-token ] && echo --admin-token-file /etc/uzenet-relay/admin-token)'
WorkingDirectory=/var/lib/uzenet-relay
Restart=always
RestartSec=2
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=full
ProtectHome=true
ReadWritePaths=/var/lib/uzenet-relay

[Install]
WantedBy=multi-user.target
UNIT
echo "==> Installing browser WebSocket gateway (emulator lobby) ..."
sudo install -m 0755 uzenet-relay-ws.py /usr/local/bin/uzenet-relay-ws
sudo tee /etc/systemd/system/uzenet-relay-ws.service >/dev/null <<'UNIT'
[Unit]
Description=UzeNet relay WebSocket gateway for browser emulators (/emu_lobby/ws)
After=network-online.target uzenet-relay.service
Wants=network-online.target

[Service]
Type=simple
User=uzenet-relay
Group=uzenet-relay
EnvironmentFile=-/etc/uzenet-relay/uzenet-relay.conf
# Only pages from the site itself may connect (see the script); add more
# sites with UZENET_RELAY_WS_ORIGINS=https://a.example,https://b.example.
ExecStart=/bin/sh -c 'exec /usr/bin/python3 /usr/local/bin/uzenet-relay-ws --bind 127.0.0.1 --port "$${UZENET_RELAY_WS_PORT:-43811}" --relay-host 127.0.0.1 --relay-port "$${UZENET_RELAY_PORT:-43810}" --trust-proxy'
Restart=always
RestartSec=2
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=full
ProtectHome=true

[Install]
WantedBy=multi-user.target
UNIT
echo "==> Reloading and enabling services ..."
sudo systemctl daemon-reload
sudo systemctl enable --now uzenet-relay.service
sudo systemctl restart uzenet-relay.service
sudo systemctl enable --now uzenet-relay-ws.service
sudo systemctl restart uzenet-relay-ws.service
echo "==> Done."
echo "Service: systemctl status uzenet-relay uzenet-relay-ws"
echo "Caddy must proxy /emu_lobby/ws to 127.0.0.1:43811 (install-uzenet-core.sh does)."
echo "Config:  /etc/uzenet-relay/uzenet-relay.conf"
echo "Chat:    /etc/uzenet-relay/chat-blocklist.txt; moderate with: sudo uzenet-relay-admin list"
