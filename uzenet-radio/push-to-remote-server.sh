#!/usr/bin/env bash
set -euo pipefail

usage() {
	cat <<'EOF'
Usage:
	./push-to-remote-server.sh -u USER [-p PASS] [-h HOST] [-P PORT] [-d REMOTE_DIR] [--no-atomic] [--include-git] [--exclude PATTERN ...]

Defaults:
	HOST:        uzenet.us
	PORT:        22
	REMOTE_DIR:  ~/uzenet-master
	ATOMIC:      on (swap into place; keeps a backup)
	EXCLUDES:    tar --exclude-vcs (so .git/.svn/etc are excluded)

Notes:
	- For non-interactive password auth, install sshpass on your local machine.
	- Prefer SSH keys long-term.

Examples:
	./push-to-remote-server.sh -u root -p 'yourpass'
	./push-to-remote-server.sh -u lee -h uzenet.us -d '~/uzenet-master'
	./push-to-remote-server.sh -u lee --no-atomic --include-git
	./push-to-remote-server.sh -u lee --exclude 'build/*' --exclude '*.o'
EOF
}

HOST="uzenet.us"
PORT="22"
USER=""
PASS=""
REMOTE_DIR="~/uzenet-master"
ATOMIC="1"
INCLUDE_GIT="0"
EXTRA_EXCLUDES=()

while [[ $# -gt 0 ]]; do
	case "$1" in
		-u|--user)
			USER="${2:-}"; shift 2;;
		-p|--password)
			PASS="${2:-}"; shift 2;;
		-h|--host)
			HOST="${2:-}"; shift 2;;
		-P|--port)
			PORT="${2:-}"; shift 2;;
		-d|--dir)
			REMOTE_DIR="${2:-}"; shift 2;;
		--no-atomic)
			ATOMIC="0"; shift;;
		--include-git)
			INCLUDE_GIT="1"; shift;;
		--exclude)
			EXTRA_EXCLUDES+=("${2:-}"); shift 2;;
		--help|-help|-?)
			usage; exit 0;;
		*)
			echo "Unknown arg: $1" >&2
			usage
			exit 2;;
	esac
done

if [[ -z "$USER" ]]; then
	echo "Missing -u/--user" >&2
	usage
	exit 2
fi

ROOT_DIR="$(pwd)"
ROOT_NAME="$(basename "$ROOT_DIR")"

SSH_OPTS=(
	-p "$PORT"
	-o "StrictHostKeyChecking=accept-new"
	-o "ServerAliveInterval=15"
	-o "ServerAliveCountMax=3"
)

SCP_OPTS=(
	-P "$PORT"
	-o "StrictHostKeyChecking=accept-new"
	-o "ServerAliveInterval=15"
	-o "ServerAliveCountMax=3"
)

have_sshpass() {
	command -v sshpass >/dev/null 2>&1
}

run_ssh() {
	if [[ -n "$PASS" ]]; then
		if ! have_sshpass; then
			echo "sshpass not found. Install it or omit -p to use interactive password entry." >&2
			exit 3
		fi
		SSHPASS="$PASS" sshpass -e ssh "${SSH_OPTS[@]}" "$USER@$HOST" "$@"
	else
		ssh "${SSH_OPTS[@]}" "$USER@$HOST" "$@"
	fi
}

run_scp() {
	if [[ -n "$PASS" ]]; then
		if ! have_sshpass; then
			echo "sshpass not found. Install it or omit -p to use interactive password entry." >&2
			exit 3
		fi
		SSHPASS="$PASS" sshpass -e scp "${SCP_OPTS[@]}" "$@"
	else
		scp "${SCP_OPTS[@]}" "$@"
	fi
}

# If no -p provided, allow PASS from env, or prompt (silent).
if [[ -z "$PASS" ]]; then
	if [[ -n "${UZENET_SSH_PASS:-}" ]]; then
		PASS="$UZENET_SSH_PASS"
	else
		if [[ -t 0 ]]; then
			read -r -s -p "SSH password for $USER@$HOST (leave blank for key/agent): " PASS || true
			echo ""
		fi
	fi
fi

TMP_TAR="$(mktemp -t "${ROOT_NAME}.XXXXXX.tgz")"
trap 'rm -f "$TMP_TAR" >/dev/null 2>&1 || true' EXIT

TAR_ARGS=(
	-czf "$TMP_TAR"
	--warning=no-file-changed
)

if [[ "$INCLUDE_GIT" == "0" ]]; then
	TAR_ARGS+=(--exclude-vcs)
fi

for pat in "${EXTRA_EXCLUDES[@]}"; do
	TAR_ARGS+=(--exclude="$pat")
done

# Pack everything in current directory
tar "${TAR_ARGS[@]}" -C "$ROOT_DIR" .

REMOTE_TMP="/tmp/${ROOT_NAME}.$(date +%s).$$.tgz"
REMOTE_NEW="${REMOTE_DIR}.new.$(date +%s).$$"
REMOTE_BAK="${REMOTE_DIR}.bak.$(date +%s)"

# Upload tarball
run_scp "$TMP_TAR" "$USER@$HOST:$REMOTE_TMP"

# Unpack on remote
if [[ "$ATOMIC" == "1" ]]; then
	run_ssh "bash -lc 'set -euo pipefail
		mkdir -p \"$REMOTE_NEW\"
		tar -xzf \"$REMOTE_TMP\" -C \"$REMOTE_NEW\"
		rm -f \"$REMOTE_TMP\"
		if [[ -d \"$REMOTE_DIR\" ]]; then
			rm -rf \"$REMOTE_BAK\" || true
			mv \"$REMOTE_DIR\" \"$REMOTE_BAK\"
		fi
		mv \"$REMOTE_NEW\" \"$REMOTE_DIR\"
		echo \"Deployed to: $REMOTE_DIR\"
		if [[ -d \"$REMOTE_BAK\" ]]; then
			echo \"Backup kept at: $REMOTE_BAK\"
		fi
	'"
else
	run_ssh "bash -lc 'set -euo pipefail
		mkdir -p \"$REMOTE_DIR\"
		tar -xzf \"$REMOTE_TMP\" -C \"$REMOTE_DIR\"
		rm -f \"$REMOTE_TMP\"
		echo \"Deployed into existing: $REMOTE_DIR\"
	'"
fi

echo "Done."
