#!/usr/bin/env bash
set -euo pipefail
[[ $# -eq 1 ]] || { echo "Usage: $0 IMAGE.iso" >&2; exit 2; }
ISO="$1"
[[ -f "$ISO" ]] || { echo "ERROR: ISO not found: $ISO" >&2; exit 1; }
command -v xorriso >/dev/null 2>&1 || { echo "ERROR: xorriso is required" >&2; exit 1; }
tmp="$(mktemp -d "${TMPDIR:-/tmp}/uzenet-iso-verify.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
xorriso -osirrox on -indev "$ISO" -extract /boot/grub/grub.cfg "$tmp/grub.cfg" >/dev/null 2>&1
xorriso -osirrox on -indev "$ISO" -extract /uzenet/nocloud/user-data "$tmp/user-data" >/dev/null 2>&1
xorriso -osirrox on -indev "$ISO" -extract /uzenet/nocloud/meta-data "$tmp/meta-data" >/dev/null 2>&1
xorriso -osirrox on -indev "$ISO" -extract /uzenet/payload/build-manifest.json "$tmp/build-manifest.json" >/dev/null 2>&1
xorriso -osirrox on -indev "$ISO" -extract /uzenet/payload/uzenet-master.tar.gz "$tmp/uzenet-master.tar.gz" >/dev/null 2>&1

grep -q 'Install UzeNet Server 26.04 LTS' "$tmp/grub.cfg"
grep -Fq 'autoinstall ds=nocloud\;s=/cdrom/uzenet/nocloud/' "$tmp/grub.cfg"
grep -q 'interactive-sections:' "$tmp/user-data"
grep -q 'uzenet-master.tar.gz' "$tmp/build-manifest.json"
tar -tzf "$tmp/uzenet-master.tar.gz" | grep -q '^uzenet-master/install-uzenet-core.sh$'
python3 - "$tmp/build-manifest.json" <<'PY'
import json,sys
p=json.load(open(sys.argv[1],encoding='utf-8'))
assert p['schema']==1
assert p['product']=='UzeNet Server Install Media'
assert p['ubuntu_version']=='26.04'
assert p['architecture']=='amd64'
PY
echo "PASS: UzeNet Server ISO structure and boot entry"
