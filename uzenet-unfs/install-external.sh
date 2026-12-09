#!/bin/bash
# Install only the external worker/config and a Room drop-in; preserve Room's unit.
set -euo pipefail
cd "$(dirname "$0")"
service_user=${UNFS_USER:-$(systemctl show uzenet-room -p User --value)}
test -n "$service_user"
service_group=$(id -gn "$service_user")
install -d -m 755 /usr/local/lib/uzenet-unfs
if ! test -d /etc/uzenet/unfs; then
    install -d -m 750 -o root -g "$service_group" /etc/uzenet/unfs
fi
install -m 644 external_sources.py player_formats.py index_catalog.py /usr/local/lib/uzenet-unfs/
install -m 755 external_cache.py /usr/local/lib/uzenet-unfs/
if ! test -f /etc/uzenet/unfs/external.json; then
    install -m 644 external.example.json /etc/uzenet/unfs/external.json
fi
install -d -m 750 -o "$service_user" -g "$service_group" /var/lib/uzenet/unfs/external
python3 - "$service_user" "$service_group" <<'PY'
import grp,json,os,pwd,sqlite3,sys
from pathlib import Path
uid,gid=pwd.getpwnam(sys.argv[1]).pw_uid,grp.getgrnam(sys.argv[2]).gr_gid
config=json.loads(Path('/etc/uzenet/unfs/external.json').read_text())
with sqlite3.connect(Path(config['catalog']).resolve().as_uri()+'?mode=ro',uri=True)as db:
    for root, in db.execute('SELECT root FROM exports'):
        root=Path(root)
        if root.is_symlink():raise SystemExit('export root is a symlink')
        cache=root/'.unfs-external'
        if cache.is_symlink():raise SystemExit('cache is a symlink')
        cache.mkdir(mode=0o750,exist_ok=True)
        os.chown(cache,uid,gid)
PY
cat > /etc/systemd/system/uzenet-unfs-external.service <<EOF
[Unit]
Description=UzeNet public music search and validated cache
Wants=network-online.target
After=network-online.target

[Service]
Type=simple
User=$service_user
Group=$service_group
UMask=0027
RuntimeDirectory=uzenet-unfs-external
RuntimeDirectoryMode=0750
ExecStart=/usr/bin/python3 /usr/local/lib/uzenet-unfs/external_cache.py --config /etc/uzenet/unfs/external.json
Restart=on-failure
RestartSec=3
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=full
ProtectHome=true

[Install]
WantedBy=multi-user.target
EOF
cat > /etc/systemd/system/uzenet-unfs-external-gc.service <<EOF
[Unit]
Description=Expire old UzeNet music cache files

[Service]
Type=oneshot
User=$service_user
Group=$service_group
UMask=0027
ExecStart=/usr/bin/python3 /usr/local/lib/uzenet-unfs/external_cache.py --config /etc/uzenet/unfs/external.json --gc
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=full
ProtectHome=true
EOF
cat > /etc/systemd/system/uzenet-unfs-external-gc.timer <<'EOF'
[Unit]
Description=Daily UzeNet music cache maintenance

[Timer]
OnCalendar=daily
Persistent=true
RandomizedDelaySec=15m

[Install]
WantedBy=timers.target
EOF
install -d -m 755 /etc/systemd/system/uzenet-room.service.d
cat > /etc/systemd/system/uzenet-room.service.d/unfs-external.conf <<'EOF'
[Unit]
Wants=uzenet-unfs-external.service
After=uzenet-unfs-external.service

[Service]
Environment=UZENET_UNFS_EXTERNAL_SOCKET=/run/uzenet-unfs-external/worker.sock
EOF
systemctl daemon-reload
systemctl enable uzenet-unfs-external.service uzenet-unfs-external-gc.timer
# The Room binary containing external_client.inc must be installed separately.
# An existing worker may need the newly installed Python modules on upgrades.
systemctl restart uzenet-unfs-external.service
systemctl start uzenet-unfs-external-gc.timer
