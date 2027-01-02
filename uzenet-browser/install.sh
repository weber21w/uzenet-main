#!/usr/bin/env bash
# Add browser UART relay to an already-installed core; no Room restart.
set -euo pipefail
[[ $EUID == 0 ]] || { echo 'Run as root after installing UzeNet core.' >&2; exit 1; }
SOURCE=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
test -f /etc/uzenet/api.env
test -f /etc/uzenet/runtime/runtime-ca.crt
apt-get update
DEBIAN_FRONTEND=noninteractive apt-get install -y build-essential pkg-config libssl-dev libwebsockets-dev libjson-c-dev python3-websockets
make -C "$SOURCE"
install -d -m 0755 /opt/uzenet/uzenet-browser
install -m 0644 "$SOURCE/bridge.py" "$SOURCE/"*_gateway.py "$SOURCE/native_control.py" "$SOURCE/browser_chat.py" "$SOURCE/browser_rejoin.py" "$SOURCE/guests.py" "$SOURCE/endpoint.so" /opt/uzenet/uzenet-browser/
install -m 0755 "$SOURCE/packet-frontend" /opt/uzenet/uzenet-browser/
cat >/etc/systemd/system/uzenet-browser.service <<'UNIT'
[Unit]
Description=UzeNet authenticated browser UART relay
After=network-online.target uzenet-room.service uzenet-api.service
Wants=network-online.target
[Service]
User=uzenet
Group=uzenet
WorkingDirectory=/opt/uzenet/uzenet-browser
EnvironmentFile=/etc/uzenet/api.env
Environment=PYTHONUNBUFFERED=1
Environment=UZENET_BROWSER_CONTROL=/run/uzenet-browser/control.sock
RuntimeDirectory=uzenet-browser
RuntimeDirectoryMode=0700
ExecStart=/usr/bin/python3 /opt/uzenet/uzenet-browser/bridge.py
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
ReadWritePaths=/var/lib/uzenet
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
[Install]
WantedBy=multi-user.target
UNIT
cat >/etc/systemd/system/uzenet-packets.service <<'UNIT'
[Unit]
Description=UzeNet native browser gameplay forwarding
After=uzenet-browser.service
Requires=uzenet-browser.service
PartOf=uzenet-browser.service
[Service]
User=uzenet
Group=uzenet
EnvironmentFile=/etc/uzenet/api.env
Environment=UZENET_BROWSER_CONTROL=/run/uzenet-browser/control.sock
ExecStart=/opt/uzenet/uzenet-browser/packet-frontend
Environment=UZENET_PACKET_TLS_PORT=8443
Environment=UZENET_PACKET_TLS_CERT=/etc/uzenet/server.crt
Environment=UZENET_PACKET_TLS_KEY=/etc/uzenet/server.key
UMask=0077
NoNewPrivileges=true
PrivateTmp=true
ProtectHome=true
ProtectSystem=strict
RestrictSUIDSGID=true
Restart=on-failure
RestartSec=2
[Install]
WantedBy=multi-user.target
UNIT
# Retain the proxy routes for older clients and non-gameplay services.
python3 - <<'PY'
from pathlib import Path
p=Path('/etc/caddy/Caddyfile')
s=p.read_text()
original=s
if 'handle /browser/packets' not in s:
    needle='\thandle /api/* {'
    if s.count(needle)!=1: raise SystemExit('Expected one API route in Caddyfile; configure /browser/packets manually.')
    s=s.replace(needle,'\thandle /browser/packets {\n\t\treverse_proxy 127.0.0.1:8766\n\t}\n'+needle)
if 'handle /browser/ws' not in s:
    needle='\thandle /api/* {'
    if s.count(needle)!=1: raise SystemExit('Expected one API route in Caddyfile; configure /browser/ws manually.')
    s=s.replace(needle,'\thandle /browser/ws {\n\t\treverse_proxy 127.0.0.1:8765\n\t}\n'+needle)
if 'handle /browser/chat' not in s:
    needle='\thandle /api/* {'
    if s.count(needle)!=1: raise SystemExit('Expected one API route in Caddyfile; configure /browser/chat manually.')
    s=s.replace(needle,'\thandle /browser/chat {\n\t\treverse_proxy 127.0.0.1:8765\n\t}\n'+needle)
if s != original:
    check=Path('/etc/caddy/Caddyfile.browser-candidate')
    check.write_text(s)
    import subprocess
    subprocess.run(['caddy','validate','--adapter','caddyfile','--config',str(check)],check=True)
    backup=Path('/etc/caddy/Caddyfile.before-browser')
    if not backup.exists(): backup.write_text(original)
    check.replace(p)
PY
systemctl daemon-reload
systemctl enable uzenet-browser.service uzenet-packets.service
systemctl restart uzenet-browser.service
systemctl restart uzenet-packets.service
systemctl reload caddy
systemctl is-active --quiet uzenet-browser.service
systemctl is-active --quiet uzenet-packets.service
if command -v ufw >/dev/null; then ufw allow 8443/tcp; fi
hook=/etc/letsencrypt/renewal-hooks/deploy/uzenet-cert
if [[ -f "$hook" ]] && ! grep -q 'try-restart uzenet-packets.service' "$hook"; then
    printf '\nsystemctl try-restart uzenet-packets.service\n' >> "$hook"
fi
echo 'Native gameplay uses direct WSS on TCP 8443; allow this port in the cloud firewall.'
