#!/usr/bin/env bash
set -euo pipefail

usage(){
	cat <<'EOF'
Usage:
	./deploy-all-uzenet-remote.sh -r user@host [-p port] [-i keyfile] [-P sshpass] [--sudo-pass PASS]
	                             [--remote-dir DIR] [--subdirs "uzenet-room uzenet-identity ..."]
	                             [--continue]

Defaults:
	-r            (required)
	-p            22
	--remote-dir  $HOME/uzenet-master
	--subdirs     (empty = all uzenet-* dirs via root Makefile)
	--continue    off (fail fast)

Notes:
	- If you pass -P, you need sshpass installed locally.
	- --sudo-pass is only needed if the remote user does NOT have passwordless sudo.
	- This script uploads a tarball, extracts to a new dir, swaps atomically, then builds/installs.

Examples:
	./deploy-all-uzenet-remote.sh -r lee@uzenet.us -i ~/.ssh/id_ed25519
	./deploy-all-uzenet-remote.sh -r root@uzenet.us -P 'sshpassword'
	./deploy-all-uzenet-remote.sh -r lee@uzenet.us -i ~/.ssh/id_ed25519 --subdirs "uzenet-identity uzenet-room uzenet-radio"
EOF
}

REMOTE=""
PORT="22"
KEYFILE=""
SSHPASS_VALUE=""
SUDO_PASS=""
REMOTE_DIR='$HOME/uzenet-master'
SUBDIRS=""
CONTINUE="0"

while [[ $# -gt 0 ]]; do
	case "$1" in
		-r) REMOTE="${2:-}"; shift 2;;
		-p) PORT="${2:-}"; shift 2;;
		-i) KEYFILE="${2:-}"; shift 2;;
		-P) SSHPASS_VALUE="${2:-}"; shift 2;;
		--sudo-pass) SUDO_PASS="${2:-}"; shift 2;;
		--remote-dir) REMOTE_DIR="${2:-}"; shift 2;;
		--subdirs) SUBDIRS="${2:-}"; shift 2;;
		--continue) CONTINUE="1"; shift;;
		-h|--help) usage; exit 0;;
		*) echo "Unknown arg: $1" >&2; usage; exit 2;;
	esac
done

if [[ -z "$REMOTE" ]]; then
	echo "Missing -r user@host" >&2
	usage
	exit 2
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT_DIR="$SCRIPT_DIR"

# Build tarball of repo (exclude VCS + some common junk)
TMP_TAR="$(mktemp -t uzenet-master.XXXXXX.tgz)"
trap 'rm -f "$TMP_TAR" >/dev/null 2>&1 || true' EXIT

tar -czf "$TMP_TAR" \
	--exclude-vcs \
	--exclude='./.git' \
	--exclude='./.git/*' \
	--exclude='./**/.git' \
	--exclude='./**/.git/*' \
	--exclude='./**/*.o' \
	--exclude='./**/*.a' \
	--exclude='./**/*.so' \
	--exclude='./**/*.tmp' \
	--exclude='./**/*.swp' \
	-C "$ROOT_DIR" .

# SSH/SCP wrappers
SSH_BASE_OPTS=(
	-p "$PORT"
	-o StrictHostKeyChecking=accept-new
	-o ServerAliveInterval=15
	-o ServerAliveCountMax=3
)

if [[ -n "$KEYFILE" ]]; then
	SSH_BASE_OPTS+=(-i "$KEYFILE")
fi

need_sshpass(){
	command -v sshpass >/dev/null 2>&1 || {
		echo "sshpass not found (needed because -P was used)." >&2
		exit 3
	}
}

run_ssh(){
	if [[ -n "$SSHPASS_VALUE" ]]; then
		need_sshpass
		SSHPASS="$SSHPASS_VALUE" sshpass -e ssh "${SSH_BASE_OPTS[@]}" "$REMOTE" "$@"
	else
		ssh "${SSH_BASE_OPTS[@]}" "$REMOTE" "$@"
	fi
}

run_scp(){
	if [[ -n "$SSHPASS_VALUE" ]]; then
		need_sshpass
		SSHPASS="$SSHPASS_VALUE" sshpass -e scp -P "$PORT" \
			-o StrictHostKeyChecking=accept-new \
			-o ServerAliveInterval=15 \
			-o ServerAliveCountMax=3 \
			${KEYFILE:+-i "$KEYFILE"} \
			"$@"
	else
		scp -P "$PORT" \
			-o StrictHostKeyChecking=accept-new \
			-o ServerAliveInterval=15 \
			-o ServerAliveCountMax=3 \
			${KEYFILE:+-i "$KEYFILE"} \
			"$@"
	fi
}

TS="$(date +%s)"
REMOTE_TAR="/tmp/uzenet-master.$TS.tgz"

echo "[deploy] Uploading tarball..."
run_scp "$TMP_TAR" "$REMOTE:$REMOTE_TAR"

# Remote deploy body
REMOTE_SCRIPT=$(cat <<'EOS'
set -euo pipefail

REMOTE_TAR="$1"
REMOTE_DIR_RAW="$2"
SUBDIRS="$3"
CONTINUE="$4"
SUDO_PASS="$5"

# Expand $HOME etc
REMOTE_DIR="$(bash -lc "echo ${REMOTE_DIR_RAW}")"

LOCK="/tmp/uzenet-deploy.lock"
exec 9>"$LOCK"
if ! flock -n 9; then
	echo "[deploy] Another deploy is running (lock: $LOCK)" >&2
	exit 4
fi

need(){
	command -v "$1" >/dev/null 2>&1 || { echo "[deploy] missing: $1" >&2; exit 5; }
}

need tar
need bash
need make

echo "[deploy] Using remote dir: $REMOTE_DIR"

NEW_DIR="${REMOTE_DIR}.new.$(date +%s)"
BAK_DIR="${REMOTE_DIR}.bak.$(date +%s)"

mkdir -p "$NEW_DIR"
tar -xzf "$REMOTE_TAR" -C "$NEW_DIR"
rm -f "$REMOTE_TAR"

# Atomic swap
if [[ -d "$REMOTE_DIR" ]]; then
	mv "$REMOTE_DIR" "$BAK_DIR"
fi
mv "$NEW_DIR" "$REMOTE_DIR"

cd "$REMOTE_DIR"

# If fix-line-endings.sh exists, run it (don’t fail deploy if it doesn’t)
if [[ -x ./fix-line-endings.sh ]]; then
	./fix-line-endings.sh || true
fi

# Refresh third_party (important if any vendored files are stale/corrupted)
if [[ -x ./third_party/fetch-third-party.sh ]]; then
	./third_party/fetch-third-party.sh
fi

# sudo helper
run_sudo(){
	if sudo -n true 2>/dev/null; then
		sudo "$@"
		return 0
	fi
	if [[ -n "$SUDO_PASS" ]]; then
		printf '%s\n' "$SUDO_PASS" | sudo -S "$@"
		return 0
	fi
	echo "[deploy] sudo requires a password; re-run with --sudo-pass or configure passwordless sudo." >&2
	exit 6
}

echo "[deploy] Installing dependencies (Ubuntu 22)..."
if [[ -x ./install-dependencies.sh ]]; then
	run_sudo ./install-dependencies.sh
else
	echo "[deploy] install-dependencies.sh missing" >&2
	exit 7
fi

# Build
echo "[deploy] Building..."
if [[ -n "$SUBDIRS" ]]; then
	make SUBDIRS="$SUBDIRS" CONTINUE="$CONTINUE" all
else
	make CONTINUE="$CONTINUE" all
fi

# Install (should restart services)
echo "[deploy] Installing/restarting services..."
if [[ -n "$SUBDIRS" ]]; then
	run_sudo make SUBDIRS="$SUBDIRS" CONTINUE="$CONTINUE" install
else
	run_sudo make CONTINUE="$CONTINUE" install
fi

echo "[deploy] Status:"
if [[ -n "$SUBDIRS" ]]; then
	make SUBDIRS="$SUBDIRS" CONTINUE="$CONTINUE" status || true
else
	make CONTINUE="$CONTINUE" status || true
fi

echo "[deploy] Done. Backup kept at: $BAK_DIR"
EOS
)

echo "[deploy] Running remote build/install..."
run_ssh "bash -lc '$(printf "%q" "$REMOTE_SCRIPT")' -- '$REMOTE_TAR' $(printf "%q" "$REMOTE_DIR") $(printf "%q" "$SUBDIRS") $(printf "%q" "$CONTINUE") $(printf "%q" "$SUDO_PASS")"
echo "[deploy] Complete."
