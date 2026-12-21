#!/usr/bin/env bash
set -euo pipefail

# UzenetTube Streaming Sidecar Installer (Ubuntu / Debian)
#
# Installs:
#   - /opt/uzenet/uzenet-tube/        (Python UMX1 UDP + WebSocket server + C99 libuzenettube.so)
#   - /var/lib/uzenet-tube/demos/     (auto-generated 45s demo reel + any custom .mp4/.webm clips)
#   - /usr/local/bin/yt-dlp           (latest standalone yt-dlp release)
#   - /etc/systemd/system/uzenet-tube.service (UDP :8444 + local WebSocket 127.0.0.1:8445)
#   - /etc/caddy/Caddyfile            (adds `handle /tube/ws { reverse_proxy 127.0.0.1:8445 }` if present)
#
# Optional YouTube cookies for datacenter/cloud hosts (e.g. AWS Lightsail/EC2):
#   YouTube often requires cookies on cloud IPs ("Sign in to confirm you're not a bot").
#   Search, thumbnails, and local/demo videos work without cookies; supplying a Netscape
#   cookies.txt activates live YouTube video streaming immediately (no restart required).
#
# Usage:
#   sudo ./install-uzenet-tube.sh
#   sudo ./install-uzenet-tube.sh --cookies-file /path/to/youtube-cookies.txt

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEPLOY_DIR="/opt/uzenet/uzenet-tube"
DEMO_DIR="/var/lib/uzenet-tube/demos"
COOKIES_DEST="/etc/uzenet/tube-cookies.txt"
SERVICE_USER="uzenet"
SERVICE_GROUP="uzenet"
COOKIES_SRC="${UZENETTUBE_COOKIES_SRC:-}"
MAX_SESSIONS="${UZENETTUBE_MAX_SESSIONS:-4}"
UDP_PORT="${UZENETTUBE_UDP_PORT:-8444}"
WS_PORT="${UZENETTUBE_WS_PORT:-8445}"

usage() {
	cat <<EOF
Usage: sudo $0 [options]

Options:
  --cookies-file PATH   Install a Netscape-format YouTube cookies.txt to $COOKIES_DEST
  --max-sessions N      Max concurrent ffmpeg transcoding sessions (default: $MAX_SESSIONS)
  --udp-port PORT       UMX1 UDP port (default: $UDP_PORT)
  --ws-port PORT        Local WebSocket bridge port for Caddy /tube/ws (default: $WS_PORT)
  -h, --help            Show this help
EOF
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--cookies-file) COOKIES_SRC="$2"; shift 2 ;;
		--max-sessions) MAX_SESSIONS="$2"; shift 2 ;;
		--udp-port)     UDP_PORT="$2"; shift 2 ;;
		--ws-port)      WS_PORT="$2"; shift 2 ;;
		-h|--help)      usage; exit 0 ;;
		*)              echo "ERROR: unknown argument: $1" >&2; usage; exit 1 ;;
	esac
done

[[ "$(id -u)" -eq 0 ]] || { echo "ERROR: run as root (sudo $0)" >&2; exit 1; }

echo "[1/6] Installing runtime packages (python3, numpy, websockets, ffmpeg, gcc, curl)..."
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq python3 python3-numpy python3-websockets ffmpeg gcc curl ca-certificates

echo "[2/6] Ensuring latest yt-dlp is installed at /usr/local/bin/yt-dlp..."
curl -fsSL https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp -o /usr/local/bin/yt-dlp.tmp
chmod 755 /usr/local/bin/yt-dlp.tmp
mv -f /usr/local/bin/yt-dlp.tmp /usr/local/bin/yt-dlp

echo "[3/6] Ensuring service user '$SERVICE_USER' and directories exist..."
if ! id "$SERVICE_USER" >/dev/null 2>&1; then
	useradd --system --home /var/lib/uzenet --create-home --shell /usr/sbin/nologin "$SERVICE_USER"
fi
mkdir -p "$DEPLOY_DIR" "$DEMO_DIR" /etc/uzenet

echo "[4/6] Deploying UzenetTube server files and compiling native C99 encoder..."
cp -f "$SCRIPT_DIR/umx_server.py" "$SCRIPT_DIR/tls_server.py" "$DEPLOY_DIR/"
rm -rf "$DEPLOY_DIR/uzenettube" "$DEPLOY_DIR/csrc"
cp -r "$SCRIPT_DIR/uzenettube" "$SCRIPT_DIR/csrc" "$DEPLOY_DIR/"
find "$DEPLOY_DIR" -name '__pycache__' -type d -exec rm -rf {} + 2>/dev/null || true
gcc -O3 -std=c99 -shared -fPIC \
	"$DEPLOY_DIR/csrc/uzenettube_core.c" \
	-o "$DEPLOY_DIR/uzenettube/libuzenettube.so" -lm
chown -R root:root "$DEPLOY_DIR"
chmod -R a+rX "$DEPLOY_DIR"
chown -R "$SERVICE_USER:$SERVICE_GROUP" /var/lib/uzenet-tube
chmod 0750 /var/lib/uzenet-tube "$DEMO_DIR"

echo "[5/6] Configuring YouTube cookies ($COOKIES_DEST)..."
if [[ -n "$COOKIES_SRC" ]]; then
	[[ -f "$COOKIES_SRC" ]] || { echo "ERROR: cookies file not found: $COOKIES_SRC" >&2; exit 1; }
	install -o root -g "$SERVICE_GROUP" -m 0640 "$COOKIES_SRC" "$COOKIES_DEST"
	echo "  Installed cookies to $COOKIES_DEST (0640 root:$SERVICE_GROUP)."
elif [[ -f "$COOKIES_DEST" ]]; then
	chown "root:$SERVICE_GROUP" "$COOKIES_DEST"
	chmod 0640 "$COOKIES_DEST"
	echo "  Keeping existing $COOKIES_DEST (permissions verified: 0640 root:$SERVICE_GROUP)."
else
	echo "  No cookies file installed yet (demo reels, YouTube search, and thumbnails work immediately)."
fi

echo "[6/6] Installing systemd service uzenet-tube.service and Caddy /tube/ws route..."
cat >/etc/systemd/system/uzenet-tube.service <<EOF
[Unit]
Description=UzenetTube Streaming Sidecar (UMX1 UDP + WebSocket bridge)
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
User=$SERVICE_USER
Group=$SERVICE_GROUP
WorkingDirectory=$DEPLOY_DIR
Environment=PYTHONUNBUFFERED=1
Environment=PATH=/opt/uzenet/runtimes/node-v24.24.0/bin:/usr/local/bin:/usr/bin:/bin
Environment=XDG_CACHE_HOME=/var/lib/uzenet-tube/cache
ExecStart=/usr/bin/python3 $DEPLOY_DIR/umx_server.py --host 0.0.0.0 --port $UDP_PORT --ws-host 127.0.0.1 --ws-port $WS_PORT --web-port 0 --demo-dir $DEMO_DIR --cookies $COOKIES_DEST --max-sessions $MAX_SESSIONS
StateDirectory=uzenet-tube
StateDirectoryMode=0750
UMask=0027
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/uzenet-tube
RestrictSUIDSGID=true
MemoryHigh=384M
MemoryMax=512M
Restart=on-failure
RestartSec=3
SyslogIdentifier=uzenet-tube

[Install]
WantedBy=multi-user.target
EOF

systemctl daemon-reload
systemctl enable uzenet-tube.service
systemctl restart uzenet-tube.service

if [[ -f /etc/caddy/Caddyfile ]] && ! grep -q '/tube/ws' /etc/caddy/Caddyfile; then
	cp /etc/caddy/Caddyfile "/etc/caddy/Caddyfile.bak-pre-tube-$(date +%Y%m%d%H%M%S)"
	python3 - "$WS_PORT" <<'PY'
import sys
from pathlib import Path
ws_port = sys.argv[1]
p = Path("/etc/caddy/Caddyfile")
txt = p.read_text(encoding="utf-8")
add = f"\thandle /tube/ws {{\n\t\treverse_proxy 127.0.0.1:{ws_port}\n\t}}\n"
for anchor in ("\thandle /browser/ws {\n\t\treverse_proxy 127.0.0.1:8765\n\t}\n", "\thandle /api/* {\n\t\treverse_proxy 127.0.0.1:5000\n\t}\n"):
    if anchor in txt:
        txt = txt.replace(anchor, anchor + add, 1)
        p.write_text(txt, encoding="utf-8")
        break
PY
	caddy validate --config /etc/caddy/Caddyfile
	systemctl reload caddy || systemctl restart caddy
fi

sleep 2
systemctl is-active --quiet uzenet-tube.service || {
	echo "ERROR: uzenet-tube.service failed to start" >&2
	journalctl -u uzenet-tube.service -n 20 --no-pager >&2
	exit 1
}

cat <<EOF

UzenetTube sidecar installed and running!
  - UMX1 UDP:    0.0.0.0:$UDP_PORT
  - WebSocket:   127.0.0.1:$WS_PORT (Caddy: /tube/ws)
  - Demo clips:  $DEMO_DIR (drop extra .mp4/.webm files here)
  - Cookies:     $COOKIES_DEST

To enable live YouTube video playback on cloud/datacenter IPs:
  1. Open a fresh Private/Incognito browser window, sign in to YouTube (ideally a
     dedicated account), export youtube.com cookies in Netscape cookies.txt format
     (e.g. via "Get cookies.txt LOCALLY"), then IMMEDIATELY close that Private
     window without browsing YouTube in it so YouTube does not rotate the cookies.
  2. Copy cookies.txt to the server and install with restricted permissions:
       sudo install -o root -g $SERVICE_GROUP -m 0640 cookies.txt $COOKIES_DEST
  3. No restart is required: umx_server.py checks $COOKIES_DEST dynamically on each play.
  4. Verify on the server:
       sudo -u $SERVICE_USER /usr/local/bin/yt-dlp --cookies $COOKIES_DEST --simulate --get-title "https://www.youtube.com/watch?v=Te6MFoJr91E"
EOF
