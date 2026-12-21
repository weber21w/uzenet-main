#!/usr/bin/env bash
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
	echo "Must run as root." >&2
	exit 1
fi

echo "→ Installing build dependencies..."
apt update
DEBIAN_FRONTEND=noninteractive apt install -y \
	libsqlite3-dev libssl-dev

echo "→ Ensuring uzenet user exists..."
if ! id -u uzenet >/dev/null 2>&1; then
	useradd --system --home /var/lib/uzenet --shell /usr/sbin/nologin uzenet
fi

echo "→ Building uzenet-phone-server..."
cd "$(dirname "$0")"
make clean || true
make

echo "→ Installing binary..."
install -m 755 uzenet-phone-server /usr/local/bin/uzenet-phone-server

echo "→ Creating runtime directories..."
mkdir -p /run/uzenet /etc/uzenet
chown uzenet:uzenet /run/uzenet
chmod 755 /run/uzenet

if [ ! -r /etc/uzenet/api.env ]; then
	echo "Missing /etc/uzenet/api.env; install UzeNet core first." >&2
	exit 1
fi

if [ ! -e /etc/uzenet/phone.env ]; then
	cat > /etc/uzenet/phone.env <<'EOF'
# Optional overrides for uzenet-phone-server.
# Shared VoIP.ms trunk credentials and daily quotas are configured in the
# UzeNet Admin web panel (/admin/) and stored encrypted in accounts.db.
#
# Set UZENET_PHONE_PUBLIC_IP if the server sits behind NAT so SIP Contact/SDP
# advertise your public IPv4 address.
#UZENET_PHONE_PUBLIC_IP=
#UZENET_PHONE_UDP_PORT=57431
#UZENET_PHONE_COOLDOWN_SEC=5
EOF
	chown root:uzenet /etc/uzenet/phone.env
	chmod 640 /etc/uzenet/phone.env
fi

echo "→ Writing systemd service unit..."
cat > /etc/systemd/system/uzenet-phone.service <<'EOF'
[Unit]
Description=UzeNet Phone SIP/VoIP Gateway
Wants=network-online.target
After=network-online.target uzenet-room.service
Requires=uzenet-room.service

[Service]
Type=simple
User=uzenet
Group=uzenet
EnvironmentFile=/etc/uzenet/api.env
EnvironmentFile=-/etc/uzenet/room-network.env
EnvironmentFile=-/etc/uzenet/phone.env
ExecStart=/usr/local/bin/uzenet-phone-server
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/run/uzenet /var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2

[Install]
WantedBy=multi-user.target
EOF

echo "→ Enabling and starting service..."
systemctl daemon-reload
systemctl enable uzenet-phone
systemctl restart uzenet-phone

echo "uzenet-phone installed. Configure your shared VoIP.ms trunk in /admin/ and personal SIP in /account.html."
