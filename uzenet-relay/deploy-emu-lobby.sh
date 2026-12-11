#!/usr/bin/env bash
# Deploys the emulator lobby from a commit of this repository to a server that
# already runs it (installed once with install-uzenet-relay.sh): uzenet-relay,
# its WebSocket gateway and admin tool, their systemd units, and the
# /emu_lobby page files (index.html, lobby.js).
#
#   uzenet-relay/deploy-emu-lobby.sh [options] COMMIT
#
#     --host USER@HOST     server to deploy to (default ubuntu@uzenet.us)
#     --identity FILE      ssh key (SSH="ssh.exe -i KEY" in the environment picks another ssh command)
#     --site-dir DIR       the site's folder on the server (default /opt/uzenet/uzenet-site)
#     --url URL            the site's address, to check it serves the new page (default https://uzenet.us)
#     --check              only show what is live and what would change; change nothing
#     --force              deploy even if a lobby match is being played, or the live
#                          files were changed by hand since the last deploy
#
# On the server, in ~/releases/emu-lobby-<commit>-<time>/, it:
#   1. builds the relay from the commit and compares every file with what is live;
#   2. stops if a lobby match is being played (restarting would end it) or if
#      the live files are not what the last deploy installed (see --force);
#   3. backs up the live files (backup/);
#   4. installs with install-uzenet-relay.sh, then the page files;
#   5. checks the services run, the relay answers lobby and chat requests, the
#      admin tool works, and the site serves the new page files;
#   6. on any failure, puts the backup back and restarts the services.
# The commit's files are recorded in /var/lib/uzenet-relay/deployed/ for the
# next run's comparison. The browser emulator (cuzebox.js/.wasm) is not part of
# this: see uzenet-site/emu_lobby/install-browser-emulator.sh.
set -euo pipefail

if [ "${1:-}" = "--remote" ]; then
	# ---- on the server, in the release folder ----------------------------
	shift
	CHECK=0 FORCE=0 SITE=/opt/uzenet/uzenet-site URL=https://uzenet.us
	while [ $# -gt 0 ]; do
		case "$1" in
			--check) CHECK=1 ;;
			--force) FORCE=1 ;;
			--site-dir) SITE="$2"; shift ;;
			--url) URL="$2"; shift ;;
			*) echo "unknown option $1" >&2; exit 2 ;;
		esac
		shift
	done
	R="$(pwd)"
	C="$R/candidate"
	B="$R/backup"
	LOBBY="$SITE/emu_lobby"
	REC=/var/lib/uzenet-relay/deployed
	COMMIT="$(cat "$R/COMMIT")"
	PAGE_FILES="index.html lobby.js"
	UNITS="uzenet-relay.service uzenet-relay-ws.service"

	echo "==> building uzenet-relay $COMMIT"
	make -s -C "$C/uzenet-relay" >/dev/null
	"$C/uzenet-relay/uzenet-relay" --help 2>&1 | grep -q -- --admin-token-file

	echo "==> live versus $COMMIT"
	changed=0
	same() { [ -f "$2" ] && cmp -s "$1" "$2"; }
	report() { if same "$1" "$2"; then echo "   same     $3"; else echo "   changes  $3"; changed=1; fi; }
	report "$C/uzenet-relay/uzenet-relay" /usr/local/bin/uzenet-relay "relay binary"
	report "$C/uzenet-relay/uzenet-relay-ws.py" /usr/local/bin/uzenet-relay-ws "gateway"
	report "$C/uzenet-relay/uzenet-relay-admin.py" /usr/local/bin/uzenet-relay-admin "admin tool"
	for f in $PAGE_FILES; do report "$C/uzenet-site/emu_lobby/$f" "$LOBBY/$f" "page $f"; done
	if [ -f "$REC/COMMIT" ]; then
		echo "   last deployed: $(cat "$REC/COMMIT")"
		hand=0
		same "$REC/uzenet-relay-ws.py" /usr/local/bin/uzenet-relay-ws || hand=1
		for f in $PAGE_FILES; do same "$REC/$f" "$LOBBY/$f" || hand=1; done
		if [ $hand = 1 ]; then
			echo "   !! live files differ from what the last deploy installed (changed by hand?)"
			[ $FORCE = 1 ] || [ $CHECK = 1 ] || { echo "stopping; look first, or use --force"; exit 1; }
		fi
	else
		echo "   last deployed: not recorded (first run of this script)"
	fi
	playing=$(python3 - <<'PY'
import socket, struct
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(2)
p = struct.pack("!IHBB32s", 0, 0, 8, 1, b"")
s.sendto(struct.pack("!IBBBBIIIHH", 0x555A524C, 1, 0x16, 0, 24, 0, 0, 0, len(p), 0) + p, ("127.0.0.1", 43810))
d = s.recv(4096)[24:]
print(sum(1 for i in range(d[4]) if d[8 + i * 144 + 111] & 0x40), struct.unpack_from("!H", d)[0])
PY
)
	echo "   lobby matches: ${playing#* } listed, ${playing%% *} being played"
	if [ $CHECK = 1 ]; then echo "==> --check: nothing changed"; exit 0; fi
	if [ $changed = 0 ]; then echo "==> already live; nothing to do"; exit 0; fi
	if [ "${playing%% *}" != 0 ] && [ $FORCE = 0 ]; then
		echo "a lobby match is being played; restarting the relay would end it. Try later, or --force."; exit 1
	fi

	echo "==> backup to $B"
	mkdir -p "$B"
	for f in /usr/local/bin/uzenet-relay /usr/local/bin/uzenet-relay-ws /usr/local/bin/uzenet-relay-admin; do
		if [ -f "$f" ]; then sudo cp -p "$f" "$B/"; fi
	done
	for u in $UNITS; do sudo cp -p "/etc/systemd/system/$u" "$B/"; done
	for f in $PAGE_FILES; do cp -p "$LOBBY/$f" "$B/"; done

	rollback() {
		echo "!! deploy failed: putting the backup back"
		for f in uzenet-relay uzenet-relay-ws; do sudo install -m 0755 "$B/$f" "/usr/local/bin/$f"; done
		if [ -f "$B/uzenet-relay-admin" ]; then sudo install -m 0755 "$B/uzenet-relay-admin" /usr/local/bin/; else sudo rm -f /usr/local/bin/uzenet-relay-admin; fi
		for u in $UNITS; do sudo install -m 0644 "$B/$u" "/etc/systemd/system/$u"; done
		for f in $PAGE_FILES; do sudo install -m 0644 "$B/$f" "$LOBBY/$f"; done
		sudo systemctl daemon-reload
		sudo systemctl restart uzenet-relay uzenet-relay-ws
		systemctl is-active uzenet-relay uzenet-relay-ws || true
		echo "!! rolled back; the release folder is $R"
	}
	trap rollback ERR

	echo "==> install"
	(cd "$C/uzenet-relay" && bash ./install-uzenet-relay.sh >"$R/install.log" 2>&1) || { tail -20 "$R/install.log"; false; }
	for f in $PAGE_FILES; do sudo install -m 0644 "$C/uzenet-site/emu_lobby/$f" "$LOBBY/$f"; done

	echo "==> checks"
	sleep 2
	systemctl is-active uzenet-relay uzenet-relay-ws
	python3 - <<'PY'
import socket, struct
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(3)
def ask(t, p):
    s.sendto(struct.pack("!IBBBBIIIHH", 0x555A524C, 1, t, 0, 24, 0, 0, 0, len(p), 0) + p, ("127.0.0.1", 43810))
    return s.recv(4096)
assert ask(0x16, struct.pack("!IHBB32s", 0, 0, 8, 1, b""))[5] == 0x38, "no lobby list"
assert ask(0x17, struct.pack("!I16s120sB3x", 0, b"", b"", 0))[5] == 0x39, "no chat"
print("   relay answers lobby list and chat")
PY
	sudo /usr/local/bin/uzenet-relay-admin list >/dev/null
	echo "   admin tool works"
	for f in $PAGE_FILES; do
		# To a file, not through a pipe: curl into a closed pipe fails the deploy.
		curl -fsS -o "$R/served-$f" "$URL/emu_lobby/$f?deploy=$COMMIT"
		cmp -s "$R/served-$f" "$LOBBY/$f" || { echo "   $URL does not serve the new $f"; false; }
	done
	echo "   $URL serves the new page files"
	trap - ERR

	sudo mkdir -p "$REC"
	sudo install -m 0644 "$C/uzenet-relay/uzenet-relay-ws.py" "$REC/uzenet-relay-ws.py"
	for f in $PAGE_FILES; do sudo install -m 0644 "$C/uzenet-site/emu_lobby/$f" "$REC/$f"; done
	echo "$COMMIT" | sudo tee "$REC/COMMIT" >/dev/null
	echo "==> deployed $COMMIT (relay sha256 $(sha256sum /usr/local/bin/uzenet-relay | cut -c1-12)); backup in $B"
	exit 0
fi

# ---- on your computer ------------------------------------------------------
HOST=ubuntu@uzenet.us
SSH="${SSH:-ssh}"
SSH_OPTS=()
PASS=()
while [ $# -gt 0 ]; do
	case "$1" in
		--host) HOST="$2"; shift ;;
		--identity) SSH_OPTS+=(-i "$2"); shift ;;
		--site-dir|--url) PASS+=("$1" "$2"); shift ;;
		--check|--force) PASS+=("$1") ;;
		-h|--help) sed -n '2,30p' "$0"; exit 0 ;;
		-*) echo "unknown option $1" >&2; exit 2 ;;
		*) COMMIT_ARG="$1" ;;
	esac
	shift
done
[ -n "${COMMIT_ARG:-}" ] || { echo "usage: $0 [options] COMMIT (see --help)" >&2; exit 2; }
REPO="$(cd "$(dirname "$0")/.." && pwd)"
SHA="$(git -C "$REPO" rev-parse --verify "$COMMIT_ARG^{commit}")"
SHORT="${SHA:0:7}"
REL="releases/emu-lobby-$SHORT-$(date +%Y%m%d-%H%M%S)"
TAR="$(mktemp)"
trap 'rm -f "$TAR"' EXIT
git -C "$REPO" archive --format=tar --prefix=candidate/ "$SHA" uzenet-relay uzenet-site/emu_lobby > "$TAR"
echo "==> $SHORT to $HOST:~/$REL"
$SSH "${SSH_OPTS[@]}" "$HOST" "mkdir -p ~/$REL && cd ~/$REL && tar -xf - && echo $SHA > COMMIT" < "$TAR"
$SSH "${SSH_OPTS[@]}" "$HOST" "cd ~/$REL && bash candidate/uzenet-relay/deploy-emu-lobby.sh --remote ${PASS[*]:-}"
