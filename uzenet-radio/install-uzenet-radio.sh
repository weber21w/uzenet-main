#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-radio"
EXEC_NAME="uzenet-radio-server"
INSTALL_PATH="/usr/local/bin/${EXEC_NAME}"
UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}.service"
HEALTH_UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}-health.service"
HEALTH_TIMER_FILE="/etc/systemd/system/${SERVICE_NAME}-health.timer"
HEALTH_EXEC="/usr/local/libexec/uzenet-radio-validate"
CONFIG_ROOT="/etc/uzenet-radio"

SERVICE_ROOT="/var/lib/uzenet-radio"
PREFERENCES_ROOT="/var/lib/uzenet/preferences"
PREFERENCES_GROUP="${UZENET_PREFERENCES_GROUP:-uzenet-preferences}"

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

# room.sock is mode 0660 and owned by the uzenet-room service principal.
# Match that principal so this sidecar can connect without making the socket
# world-writable. The attached server currently uses nobody:nogroup; the
# systemd query keeps this installer compatible if room is later migrated.
ROOM_USER="$(systemctl show uzenet-room.service -p User --value 2>/dev/null || true)"
ROOM_GROUP="$(systemctl show uzenet-room.service -p Group --value 2>/dev/null || true)"
if [[ -n "${ROOM_USER}" && -z "${ROOM_GROUP}" ]] && id -u "${ROOM_USER}" >/dev/null 2>&1; then
	ROOM_GROUP="$(id -gn "${ROOM_USER}" 2>/dev/null || true)"
fi
SERVICE_USER="${UZENET_RADIO_USER:-${ROOM_USER:-nobody}}"
SERVICE_GROUP="${UZENET_RADIO_GROUP:-${ROOM_GROUP:-nogroup}}"

echo "[${SERVICE_NAME}] Runtime principal: ${SERVICE_USER}:${SERVICE_GROUP}"
if ! getent group "${SERVICE_GROUP}" >/dev/null 2>&1; then
	groupadd --system "${SERVICE_GROUP}"
fi
if ! getent group "${PREFERENCES_GROUP}" >/dev/null 2>&1; then
	groupadd --system "${PREFERENCES_GROUP}"
fi
if ! id -u "${SERVICE_USER}" >/dev/null 2>&1; then
	useradd --system --gid "${SERVICE_GROUP}" --home "${SERVICE_ROOT}" --no-create-home --shell /usr/sbin/nologin "${SERVICE_USER}"
fi

echo "[${SERVICE_NAME}] Building..."
make clean || true
make

[[ -f "./${EXEC_NAME}" ]] || die "missing build output: ./${EXEC_NAME}"

echo "[${SERVICE_NAME}] Installing binary to ${INSTALL_PATH}..."
install -Dm 755 "./${EXEC_NAME}" "${INSTALL_PATH}"

echo "[${SERVICE_NAME}] Preparing runtime directory ${SERVICE_ROOT}..."
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${SERVICE_ROOT}"
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 /run/uzenet
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${SERVICE_ROOT}/favorites"
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${SERVICE_ROOT}/buttons"
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${SERVICE_ROOT}/state"
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${SERVICE_ROOT}/settings"
install -d -o "${SERVICE_USER}" -g "${SERVICE_GROUP}" -m 0750 "${SERVICE_ROOT}/tracks"
# Shared, setgid directory used by all UzeNet services that opt into account preferences.
install -d -o root -g "${PREFERENCES_GROUP}" -m 2770 "${PREFERENCES_ROOT}"
install -d -m 0755 "${CONFIG_ROOT}"
if [[ ! -e "${CONFIG_ROOT}/stations.tsv" ]]; then
	install -m 0644 "./stations.tsv" "${CONFIG_ROOT}/stations.tsv"
fi
install -Dm 0755 "./validate-stations.py" "${HEALTH_EXEC}"
sed -e "s/@SERVICE_USER@/${SERVICE_USER}/g" -e "s/@SERVICE_GROUP@/${SERVICE_GROUP}/g" \
	"./uzenet-radio-health.service" > "${HEALTH_UNIT_FILE}"
install -m 0644 "./uzenet-radio-health.timer" "${HEALTH_TIMER_FILE}"

echo "[${SERVICE_NAME}] Writing systemd unit ${UNIT_FILE}..."
cat > "${UNIT_FILE}" <<EOF
[Unit]
Description=UzeNet Radio Service
Wants=network-online.target
After=network-online.target uzenet-room.service

[Service]
Type=simple
User=${SERVICE_USER}
Group=${SERVICE_GROUP}
SupplementaryGroups=${PREFERENCES_GROUP}
UMask=0007
StateDirectory=uzenet-radio uzenet-radio/state uzenet-radio/tracks
StateDirectoryMode=0750
WorkingDirectory=${SERVICE_ROOT}
ExecStart=${INSTALL_PATH}
IPAddressDeny=127.0.0.0/8 10.0.0.0/8 172.16.0.0/12 192.168.0.0/16 169.254.0.0/16 ::1 fe80::/10 fc00::/7
Restart=on-failure
RestartSec=2
SyslogIdentifier=${SERVICE_NAME}
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable --now "${SERVICE_NAME}.service"
systemctl restart "${SERVICE_NAME}.service"
systemctl enable --now "${SERVICE_NAME}-health.timer"
systemctl start "${SERVICE_NAME}-health.service" || true

echo "[${SERVICE_NAME}] Done."
