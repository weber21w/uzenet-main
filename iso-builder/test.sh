#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd -- "$(dirname -- "$0")" && pwd)"
python3 "$HERE/tests/test_grub_patch.py"
python3 "$HERE/tests/test_source_bundle.py"
# Exercise payload generation without downloading a multi-gigabyte Ubuntu ISO or firmware.
"$HERE/build-uzenet-server-iso.sh" --prepare-only --no-firmware-cache >/tmp/uzenet-iso-builder-test.out
cat /tmp/uzenet-iso-builder-test.out
"$HERE/build-uzenet-server-iso.sh" --prepare-only --profile lightweight
echo "PASS: UzeNet ISO builder host tests"
