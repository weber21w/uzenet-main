#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-sim-server"
EXEC_NAME="uzenet-sim-server"
INSTALL_PATH="/usr/local/bin/${EXEC_NAME}"
UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}@.service"
SERVICE_USER="uzenet"
SERVICE_GROUP="uzenet"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

die(){
	echo "ERROR: $*" >&2
	exit 1
}

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

cd "$SCRIPT_DIR"

echo "[${SERVICE_NAME}] Installing prerequisites..."
apt update
apt install -y build-essential

echo "[${SERVICE_NAME}] Ensuring service user exists..."
if ! id -u "${SERVICE_USER}" >/dev/null 2>&1; then
	useradd --system --home /var/lib/uzenet --create-home --shell /usr/sbin/nologin "${SERVICE_USER}"
fi

echo "[${SERVICE_NAME}] Building..."
make clean || true
make

[[ -f "./${EXEC_NAME}" ]] || die "missing build output: ./${EXEC_NAME}"

echo "[${SERVICE_NAME}] Installing binary to ${INSTALL_PATH}..."
install -Dm 755 "./${EXEC_NAME}" "${INSTALL_PATH}"

echo "[${SERVICE_NAME}] Writing systemd template ${UNIT_FILE}..."
cat > "${UNIT_FILE}" <<'EOF'
[Unit]
Description=UzeNet Simulator (%i)
After=network.target

[Service]
Type=simple
User=uzenet
Group=uzenet

# Creates /run/uzenet-sim-server automatically
RuntimeDirectory=uzenet-sim-server
RuntimeDirectoryMode=0755

ExecStart=/usr/local/bin/uzenet-sim-server --game=%i --ipc=/run/uzenet-sim-server/%i.sock
Restart=on-failure
RestartSec=2

[Install]
WantedBy=multi-user.target
EOF

echo "[${SERVICE_NAME}] Reloading systemd..."
systemctl daemon-reload

echo "[${SERVICE_NAME}] Installed."
echo "To start an instance:"
echo "  sudo systemctl enable --now uzenet-sim-server@GAMECODE"
