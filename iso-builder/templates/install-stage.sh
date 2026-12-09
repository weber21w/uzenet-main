#!/usr/bin/env bash
set -euo pipefail

MEDIA_DIR=/opt/uzenet-install-media
SOURCE_ARCHIVE="$MEDIA_DIR/uzenet-master.tar.gz"
SOURCE_DIR=/opt/uzenet/source
STATE_DIR=/var/lib/uzenet-install-media

[[ "$(id -u)" == "0" ]] || { echo "install-stage must run as root" >&2; exit 1; }
[[ -f "$SOURCE_ARCHIVE" ]] || { echo "missing $SOURCE_ARCHIVE" >&2; exit 1; }

install -d -m 0755 /opt/uzenet "$SOURCE_DIR" "$STATE_DIR" /etc/update-motd.d
rm -rf "$SOURCE_DIR"/*
tar -xzf "$SOURCE_ARCHIVE" -C "$SOURCE_DIR" --strip-components=1

install -m 0755 "$MEDIA_DIR/uzenet-setup" /usr/local/sbin/uzenet-setup
install -m 0755 "$MEDIA_DIR/uzenet-iso-info" /usr/local/sbin/uzenet-iso-info
install -m 0644 "$MEDIA_DIR/install-media.env" /etc/uzenet-install-media.env
install -m 0644 "$MEDIA_DIR/build-manifest.json" /etc/uzenet-install-media.json

cat > /etc/update-motd.d/98-uzenet-firstboot <<'MOTD'
#!/bin/sh
if [ ! -e /var/lib/uzenet-install-media/configured ]; then
    echo
    echo 'UzeNet server software is preloaded.'
    echo 'Run: sudo uzenet-setup'
    echo
fi
MOTD
chmod 0755 /etc/update-motd.d/98-uzenet-firstboot

touch "$STATE_DIR/preloaded"
chmod 0644 "$STATE_DIR/preloaded"
