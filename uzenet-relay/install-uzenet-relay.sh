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
ExecStart=/usr/local/bin/uzenet-relay --bind ${UZENET_RELAY_BIND:-::} --port ${UZENET_RELAY_PORT:-43810} --state-dir ${UZENET_RELAY_STATE_DIR:-/var/lib/uzenet-relay} ${UZENET_RELAY_VERBOSE:+--verbose}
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
ExecStart=/usr/bin/python3 /usr/local/bin/uzenet-relay-ws --bind 127.0.0.1 --port ${UZENET_RELAY_WS_PORT:-43811} --relay-host 127.0.0.1 --relay-port ${UZENET_RELAY_PORT:-43810} --trust-proxy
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
