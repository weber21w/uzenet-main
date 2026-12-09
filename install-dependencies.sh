#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
DEPS_FILE="${SCRIPT_DIR}/dependencies.txt"

die(){
	echo "ERROR: $*" >&2
	exit 1
}

INSTALL_DEV="1"
MODE="install" # install | check
ORIGINAL_ARGS=("$@")

while [[ $# -gt 0 ]]; do
	case "$1" in
		--no-dev)
			INSTALL_DEV="0"; shift;;
		--check)
			MODE="check"; shift;;
		--help|-h)
			cat <<'EOF'
Usage:
	./install-dependencies.sh [--no-dev] [--check]

Modes:
	(default) install  - apt install everything needed
	--check            - only report missing packages (no installs)

Notes:
	- Reads dependencies.txt
	- If dependencies.txt contains "caddy", configures the official Caddy apt repo (install mode only)
EOF
			exit 0;;
		*)
			die "unknown arg: $1";;
	esac
done

if [[ "$(id -u)" != "0" && "$MODE" == "install" ]]; then
	exec sudo bash "$0" "${ORIGINAL_ARGS[@]}"
fi

[[ -f "$DEPS_FILE" ]] || die "missing $DEPS_FILE"

mapfile -t DEPS < <(grep -vE '^\s*($|#)' "$DEPS_FILE" | tr -d '\r')

BOOTSTRAP_DEPS=(
	ca-certificates
	curl
	gnupg
)

UZENET_DEV_DEPS=(
	build-essential
	pkg-config
	git

	libmicrohttpd-dev
	libcurl4-openssl-dev

	libavformat-dev
	libavcodec-dev
	libavutil-dev
	libswresample-dev
	libicu-dev
	libswscale-dev

	libssl-dev
	libsqlite3-dev
	libwebsockets-dev
	libjson-c-dev
	pkg-config

	ffmpeg
)

declare -A SEEN=()
ALL_DEPS=()

add_deps(){
	local p
	for p in "$@"; do
		[[ -z "$p" ]] && continue
		if [[ -z "${SEEN[$p]+x}" ]]; then
			SEEN[$p]=1
			ALL_DEPS+=("$p")
		fi
	done
}

add_deps "${BOOTSTRAP_DEPS[@]}"
add_deps "${DEPS[@]}"
if [[ "$INSTALL_DEV" == "1" ]]; then
	add_deps "${UZENET_DEV_DEPS[@]}"
fi

if [[ "$MODE" == "check" ]]; then
	missing=()
	for p in "${ALL_DEPS[@]}"; do
		dpkg -s "$p" >/dev/null 2>&1 || missing+=("$p")
	done
	if (( ${#missing[@]} > 0 )); then
		echo "Missing packages:"
		for p in "${missing[@]}"; do
			echo "  $p"
		done
		exit 2
	fi
	echo "All dependency packages are installed."
	exit 0
fi

apt update
DEBIAN_FRONTEND=noninteractive apt install -y "${BOOTSTRAP_DEPS[@]}"

# If "caddy" is in the list, ensure the official repo is configured
if printf '%s\n' "${ALL_DEPS[@]}" | grep -qx 'caddy'; then
	if [[ ! -f /etc/apt/sources.list.d/caddy-stable.list ]]; then
		mkdir -p /usr/share/keyrings

		curl -fsSL 'https://dl.cloudsmith.io/public/caddy/stable/gpg.key' \
			| gpg --dearmor -o /usr/share/keyrings/caddy-stable-archive-keyring.gpg

		curl -fsSL 'https://dl.cloudsmith.io/public/caddy/stable/debian.deb.txt' \
			> /etc/apt/sources.list.d/caddy-stable.list

		chmod o+r /usr/share/keyrings/caddy-stable-archive-keyring.gpg
		chmod o+r /etc/apt/sources.list.d/caddy-stable.list

		apt update
	fi
fi

DEBIAN_FRONTEND=noninteractive apt install -y "${ALL_DEPS[@]}"
echo "Dependencies installed."
