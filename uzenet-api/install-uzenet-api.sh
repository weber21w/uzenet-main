#!/usr/bin/env bash
set -euo pipefail

# uzenet-api installer (Ubuntu)
# - Deploys API to /opt/uzenet/uzenet-api
# - Creates venv + installs requirements.txt (flask, gunicorn, etc)
# - Installs systemd unit uzenet-api.service (bind 127.0.0.1:5000)

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

DEPLOY_ROOT="/opt/uzenet"
DEPLOY_API="$DEPLOY_ROOT/uzenet-api"

SERVICE_USER="uzenet"
SERVICE_GROUP="uzenet"

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

die(){
	echo "ERROR: $*" >&2
	exit 1
}

have(){
	command -v "$1" >/dev/null 2>&1
}

need(){
	have "$1" || die "missing required command: $1"
}

need python3
need rsync

[[ -f "$REPO_ROOT/uzenet-api/app.py" ]] || die "missing: $REPO_ROOT/uzenet-api/app.py"
[[ -f "$REPO_ROOT/uzenet-api/requirements.txt" ]] || die "missing: $REPO_ROOT/uzenet-api/requirements.txt"

echo "Installing packages..."
apt update
apt install -y python3 python3-venv python3-pip rsync openssl

echo "Ensuring service user exists..."
if ! id "$SERVICE_USER" >/dev/null 2>&1; then
	useradd --system --home /var/lib/uzenet --create-home --shell /usr/sbin/nologin "$SERVICE_USER"
fi

echo "Preparing private certificate and official ROM directories..."
install -d -m 0700 -o "$SERVICE_USER" -g "$SERVICE_GROUP" /var/lib/uzenet/cert-downloads
install -d -m 0750 -o "$SERVICE_USER" -g "$SERVICE_GROUP" /var/lib/uzenet/roms /var/lib/uzenet/rom-updater /var/lib/uzenet/replays

echo "Deploying API to $DEPLOY_API ..."
mkdir -p "$DEPLOY_API"
rsync -a --delete "$REPO_ROOT/uzenet-api/" "$DEPLOY_API/"
install -m 0644 "$REPO_ROOT/uzenet-common/uzenet_preferences.py" "$DEPLOY_API/uzenet_preferences.py"
getent group uzenet-preferences >/dev/null || groupadd --system uzenet-preferences
usermod -a -G uzenet-preferences "$SERVICE_USER"
install -d -o root -g uzenet-preferences -m 2770 /var/lib/uzenet/preferences
chown -R "$SERVICE_USER:$SERVICE_GROUP" "$DEPLOY_API"

echo "Creating venv + installing requirements..."
sudo -u "$SERVICE_USER" bash -lc "
	set -euo pipefail
	cd '$DEPLOY_API'
	python3 -m venv .venv
	./.venv/bin/pip install --upgrade pip
	./.venv/bin/pip install -r requirements.txt
"

echo "Installing systemd service: /etc/systemd/system/uzenet-api.service"
cat >/etc/systemd/system/uzenet-api.service <<EOF
[Unit]
Description=UzeNet API (Flask via Gunicorn)
After=network.target

[Service]
Type=simple
User=$SERVICE_USER
Group=$SERVICE_GROUP
WorkingDirectory=$DEPLOY_API
Environment=PYTHONUNBUFFERED=1
Environment=PATH=$DEPLOY_API/.venv/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
ExecStart=$DEPLOY_API/.venv/bin/gunicorn -c gunicorn.conf.py app:app
Restart=on-failure
RestartSec=2
TimeoutStopSec=5
KillSignal=SIGINT

[Install]
WantedBy=multi-user.target
EOF

echo "Enabling and restarting uzenet-api..."
systemctl daemon-reload
systemctl enable --now uzenet-api.service
systemctl restart uzenet-api.service

echo "Done."
echo "API: $DEPLOY_API"
echo "Health check: curl -s http://127.0.0.1:5000/api/health"

