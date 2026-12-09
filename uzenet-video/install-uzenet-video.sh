#!/usr/bin/env bash
set -euo pipefail

SERVICE_NAME="uzenet-video"
BIN_NAME="uzenet-video"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

BIN_SRC="${SCRIPT_DIR}/${BIN_NAME}"
BIN_DST="/usr/local/bin/${BIN_NAME}"
UNIT_FILE="/etc/systemd/system/${SERVICE_NAME}.service"

SERVICE_USER="uzenet"
SERVICE_GROUP="uzenet"
STATE_DIR="/var/lib/${SERVICE_NAME}"

YTDLP_URL="https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_linux"
YTDLP_DST="${STATE_DIR}/yt-dlp"

build_phase() {
	cd "${SCRIPT_DIR}"

	"${REPO_ROOT}/install-dependencies.sh"

	make clean >/dev/null 2>&1 || true
	make

	if [[ ! -x "${BIN_SRC}" ]]; then
		echo "Build failed: missing executable ${BIN_SRC}" >&2
		exit 1
	fi

	exec sudo -E bash "$0" --as-root
}

root_phase() {
	# group/user
	if ! getent group "${SERVICE_GROUP}" >/dev/null 2>&1; then
		groupadd --system "${SERVICE_GROUP}"
	fi

	if ! id -u "${SERVICE_USER}" >/dev/null 2>&1; then
		useradd \
			--system \
			--gid "${SERVICE_GROUP}" \
			--home-dir /var/lib/uzenet \
			--create-home \
			--shell /usr/sbin/nologin \
			"${SERVICE_USER}"
	fi

	# state dir
	mkdir -p "${STATE_DIR}"
	chown "${SERVICE_USER}:${SERVICE_GROUP}" "${STATE_DIR}"
	chmod 0755 "${STATE_DIR}"

	# install binary
	install -m 0755 "${BIN_SRC}" "${BIN_DST}"

	# optional yt-dlp (kept local to this service)
	if command -v curl >/dev/null 2>&1; then
		if [[ ! -x "${YTDLP_DST}" ]]; then
			curl -fsSL "${YTDLP_URL}" -o "${YTDLP_DST}"
			chmod 0755 "${YTDLP_DST}"
			chown "${SERVICE_USER}:${SERVICE_GROUP}" "${YTDLP_DST}"
		fi
	fi

	# systemd unit
	cat > "${UNIT_FILE}" <<EOF
[Unit]
Description=Uzenet Video Stream Proxy
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=${SERVICE_USER}
Group=${SERVICE_GROUP}
WorkingDirectory=${STATE_DIR}
Environment=PATH=${STATE_DIR}:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
ExecStart=${BIN_DST}
Restart=on-failure
RestartSec=1
NoNewPrivileges=true
PrivateTmp=true

[Install]
WantedBy=multi-user.target
EOF

	systemctl daemon-reload
	systemctl enable --now "${SERVICE_NAME}.service"
	systemctl restart "${SERVICE_NAME}.service" || true
	systemctl --no-pager --lines=8 status "${SERVICE_NAME}.service" || true
}

main() {
	if [[ "${1:-}" == "--as-root" ]]; then
		root_phase
		return
	fi

	if [[ "$(id -u)" == "0" ]]; then
		root_phase
		return
	fi

	build_phase
}

main "$@"
