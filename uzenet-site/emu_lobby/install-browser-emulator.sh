#!/usr/bin/env bash
# Installs the CUzeboxEX browser emulator for the emulator lobby page, so
# visitors can play lobby matches in their browser.
#
# Each CUzeboxEX release publishes CUEX-<tag>-emu-lobby-web.zip (cuzebox.js,
# cuzebox.wasm, emulator.json), built with that release's version name.
# Browser players can only play native players on the same version, so
# install the zip of the release most players use, and again after each
# release.
#
#   install-browser-emulator.sh --tag v2026.12.10          download from GitHub
#   install-browser-emulator.sh CUEX-v2026.12.10-emu-lobby-web.zip
#
# Options: --dir DIR  where the lobby page is (default: this script's folder)
#          --repo OWNER/NAME  (default weber21w/cuzebox-ex)
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
REPO="weber21w/cuzebox-ex"
TAG=""
ZIP=""
while [ $# -gt 0 ]; do
	case "$1" in
		--tag) TAG="$2"; shift 2 ;;
		--dir) DIR="$2"; shift 2 ;;
		--repo) REPO="$2"; shift 2 ;;
		-h|--help) sed -n '2,16p' "$0"; exit 0 ;;
		*) ZIP="$1"; shift ;;
	esac
done
[ -f "$DIR/lobby.js" ] || { echo "no lobby page in $DIR" >&2; exit 1; }

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
if [ -n "$TAG" ]; then
	[[ "$TAG" =~ ^[A-Za-z0-9._-]+$ ]] || { echo "bad tag $TAG" >&2; exit 1; }
	NAME="CUEX-$TAG-emu-lobby-web"
	BASE="https://github.com/$REPO/releases/download/$TAG"
	echo "==> Downloading $NAME.zip from $REPO"
	curl -fsSL -o "$TMP/$NAME.zip" "$BASE/$NAME.zip"
	curl -fsSL -o "$TMP/$NAME-SHA256SUMS.txt" "$BASE/$NAME-SHA256SUMS.txt"
	(cd "$TMP" && sha256sum -c "$NAME-SHA256SUMS.txt")
	ZIP="$TMP/$NAME.zip"
fi
[ -n "$ZIP" ] && [ -f "$ZIP" ] || { echo "give --tag TAG or the zip file" >&2; exit 1; }

mkdir "$TMP/x"
# Only the three files, by name (python3 rather than unzip, which servers
# often lack).
python3 - "$ZIP" "$TMP/x" <<'PY' || exit 1
import sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as z:
    names = set(z.namelist())
    for f in ("cuzebox.js", "cuzebox.wasm", "emulator.json"):
        if f not in names:
            sys.exit(f + " is missing from " + sys.argv[1])
        with open(sys.argv[2] + "/" + f, "wb") as out:
            out.write(z.read(f))
PY
grep -q "_netplay_web_status" "$TMP/x/cuzebox.js" || { echo "this build has no lobby netplay (FLAG_WEB_NETPLAY=1)" >&2; exit 1; }
VERSION="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$TMP/x/emulator.json")"

# The wasm first and the manifest last, so a page loading meanwhile sees
# either the old emulator or the complete new one.
install -m 0644 "$TMP/x/cuzebox.wasm" "$DIR/cuzebox.wasm.new" && mv -f "$DIR/cuzebox.wasm.new" "$DIR/cuzebox.wasm"
install -m 0644 "$TMP/x/cuzebox.js" "$DIR/cuzebox.js.new" && mv -f "$DIR/cuzebox.js.new" "$DIR/cuzebox.js"
install -m 0644 "$TMP/x/emulator.json" "$DIR/emulator.json.new" && mv -f "$DIR/emulator.json.new" "$DIR/emulator.json"
echo "==> Installed the browser emulator, CUzeboxEX $VERSION, in $DIR"
