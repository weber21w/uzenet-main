#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-uzespy"
EXEC_NAME="uzenet-uzespy"
INSTALL_PATH="/usr/local/bin/${EXEC_NAME}"
UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}.service"

SERVICE_USER="uzenet"
SERVICE_GROUP="uzenet"
SERVICE_ROOT="/var/lib/${SERVICE_NAME}"
ROM_ROOT="${SERVICE_ROOT}/roms"
ROOM_SVC_SOCK="/run/uzenet/room.sock"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

die(){
	echo "ERROR: $*" >&2
	exit 1
}

need(){
	command -v "$1" >/dev/null 2>&1 || die "missing '$1' (run ${REPO_ROOT}/install-dependencies.sh)"
}

if [[ "$(id -u)" != "0" ]]; then
	exec sudo bash "$0" "$@"
fi

need make
need systemctl

cd "$SCRIPT_DIR"

echo "[${SERVICE_NAME}] Ensuring service user exists..."
if ! id -u "${SERVICE_USER}" >/dev/null 2>&1; then
	useradd --system --home /var/lib/uzenet --create-home --shell /usr/sbin/nologin "${SERVICE_USER}"
fi

echo "[${SERVICE_NAME}] Preparing runtime directory ${SERVICE_ROOT}..."
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${SERVICE_ROOT}"
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${ROM_ROOT}"

echo "[${SERVICE_NAME}] Building..."
make clean || true
make CFLAGS+=" -DROOM_SVC_SOCK_PATH=\\\"${ROOM_SVC_SOCK}\\\" -DUZESPY_ROM_ROOT=\\\"${ROM_ROOT}\\\""

[[ -f "./${EXEC_NAME}" ]] || die "missing build output: ./${EXEC_NAME}"

echo "[${SERVICE_NAME}] Installing binary to ${INSTALL_PATH}..."
install -Dm 755 "./${EXEC_NAME}" "${INSTALL_PATH}"

echo "[${SERVICE_NAME}] Writing systemd unit ${UNIT_FILE}..."
cat > "${UNIT_FILE}" <<EOF
[Unit]
Description=UzeNet UzeSpy Sidecar (chat + sideload)
After=network.target

[Service]
Type=simple
User=${SERVICE_USER}
Group=${SERVICE_GROUP}
WorkingDirectory=${SERVICE_ROOT}
ExecStart=${INSTALL_PATH}
Restart=on-failure
RestartSec=2
SyslogIdentifier=${SERVICE_NAME}
StandardOutput=journal
StandardError=journal

# Create /run/uzenet automatically
RuntimeDirectory=uzenet
RuntimeDirectoryMode=0755

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable --now "${SERVICE_NAME}.service"
systemctl restart "${SERVICE_NAME}.service"

echo "[${SERVICE_NAME}] Done."
echo "[${SERVICE_NAME}] ROM root: ${ROM_ROOT}"
echo "[${SERVICE_NAME}] Room socket: ${ROOM_SVC_SOCK}"
