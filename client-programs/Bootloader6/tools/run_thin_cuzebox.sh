#!/usr/bin/env bash
# Interactive CUzeBox-EX launcher for UzeNet Bootloader 6 (ESP8266 Thin-Client).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BL6_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
REPO_ROOT="$(cd "$BL6_DIR/../.." && pwd)"

HEX_PATH="${BL6_HEX:-$BL6_DIR/default/thin-fit.hex}"
CUZEBOX="${CUZEBOX:-/home/datastream/dev/cuzebox-ex/cuzebox}"
UZEBOX_ROOT="${UZEBOX_ROOT:-/home/datastream/dev/uzebox-master}"

SD_DIR=""
USE_MOUSE=0
OFFLINE=0
REBUILD=0
RUN_TEST=0
UPDATER_URL="${CUZEBOX_BL6_UPDATER_URL:-}"
EXTRA_ARGS=()

usage() {
    cat <<EOF
Usage: $(basename "$0") [OPTIONS] [SD_DIR]

Launch UzeNet Bootloader 6 (thin-fit.hex) interactively in CUzeBox-EX.

Options:
  --mouse        Enable SNES Mouse emulation (MouseEnable=1, MouseTrapCursor=1)
  --offline      Disable ESP8266 emulation to test offline UN_TOOL.UZE fallback
  --url URL      Override CUZEBOX_BL6_UPDATER_URL (default: http://uzenet.us/api/roms/updater/)
  --rebuild      Rebuild thin-fit.hex before launching
  --test         Run the automated headless test suite (test_thin_cuzebox.py)
  -h, --help     Show this help

Arguments:
  SD_DIR         Directory to mount as the virtual SD card.
                 If omitted, uses /tmp/bl6-emu-sd (seeded with sample .uze ROMs if empty).

Controls:
  Joypad: Up/Down browse, Left/Right [SD]<->[NET], Select Settings, A/Start run, X save/update, B back/boot app
  Mouse:  Click [SD]/[NET]/[SET] tabs, click ROM (1x select, 2x boot), click Settings rows, right-click back/boot
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --mouse)   USE_MOUSE=1; shift ;;
        --offline) OFFLINE=1; shift ;;
        --rebuild) REBUILD=1; shift ;;
        --test)    RUN_TEST=1; shift ;;
        --url)     UPDATER_URL="${2:?missing URL after --url}"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        --)        shift; EXTRA_ARGS+=("$@"); break ;;
        -*)        echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
        *)
            if [[ -z "$SD_DIR" ]]; then
                SD_DIR="$1"
            else
                EXTRA_ARGS+=("$1")
            fi
            shift
            ;;
    esac
done

if [[ ! -x "$CUZEBOX" ]]; then
    if command -v cuzebox >/dev/null 2>&1; then
        CUZEBOX="$(command -v cuzebox)"
    else
        echo "Error: cuzebox binary not found at $CUZEBOX (set CUZEBOX=/path/to/cuzebox)" >&2
        exit 1
    fi
fi

if [[ "$REBUILD" -eq 1 || ! -f "$HEX_PATH" ]]; then
    echo "Building thin-fit.hex..."
    make -C "$BL6_DIR/default" UZEBOX_ROOT="$UZEBOX_ROOT" fit-thin
fi

if [[ "$RUN_TEST" -eq 1 ]]; then
    exec python3 "$SCRIPT_DIR/test_thin_cuzebox.py" "$CUZEBOX" "$HEX_PATH"
fi

if [[ -z "$SD_DIR" ]]; then
    SD_DIR="/tmp/bl6-emu-sd"
    mkdir -p "$SD_DIR"
    if ! ls "$SD_DIR"/*.uze "$SD_DIR"/*.UZE >/dev/null 2>&1; then
        echo "Seeding $SD_DIR with real .UZE ROMs (with 16x16 icons)..."
        copy_if_exists() {
            [[ -f "$1" ]] && cp -f "$1" "$SD_DIR/$2"
        }
        copy_if_exists "$UZEBOX_ROOT/demos/Arkanoid/default/Arkanoid.uze" "ARKANOID.UZE"
        copy_if_exists "$UZEBOX_ROOT/demos/Zombienator/default/Zombienator.uze" "ZOMBIENA.UZE"
        copy_if_exists "$UZEBOX_ROOT/demos/Wolfenduino/default/Wolfenduino.uze" "WOLF3D.UZE"
        copy_if_exists "$UZEBOX_ROOT/demos/CatacombsOfTheDamned/default/assembly3-fastpath-standard/CATACMBS.UZE" "CATACMBS.UZE"
        copy_if_exists "$UZEBOX_ROOT/demos/BootloaderUzenet/default/emulator-showcase/UZENET.UZE" "UZENET.UZE"
        copy_if_exists "$REPO_ROOT/client-programs/UzenetRadio/default/UN_RADIO.UZE" "UN_RADIO.UZE"
        copy_if_exists "$REPO_ROOT/client-programs/3dBilliards/default/3dBilliards.uze" "BILLIARD.UZE"
        copy_if_exists "$REPO_ROOT/client-programs/Contra/default/CONTRA.UZE" "CONTRA.UZE"
        copy_if_exists "$REPO_ROOT/client-programs/UNTool/default/UN_TOOL.UZE" "UN_TOOL.UZE"

        if ! ls "$SD_DIR"/*.uze "$SD_DIR"/*.UZE >/dev/null 2>&1; then
            python3 - "$SD_DIR" "$SCRIPT_DIR" <<'PY'
import pathlib, sys
sd_dir, tools_dir = pathlib.Path(sys.argv[1]), sys.argv[2]
sys.path.insert(0, tools_dir)
import test_thin_cuzebox as t

def with_globe_icon(raw_bytes, core_color):
    raw = bytearray(raw_bytes)
    for y in range(16):
        for x in range(16):
            d2 = (x - 7.5)**2 + (y - 7.5)**2
            if d2 <= 52:
                c = 0xFF if (abs(y - 7.5) < 1.2 or abs(x - 7.5) < 1.2) else (core_color if d2 <= 25 else 0xC0)
            elif d2 <= 64:
                c = 0x3F
            else:
                c = 0x40
            raw[0x4E + y * 16 + x] = c
    return bytes(raw)

(sd_dir / 'RADIO.UZE').write_bytes(with_globe_icon(t.make_uze('UzeNet Radio', 'Lee Weber', 2026, 0x5A, True), 0xF8))
(sd_dir / 'BILLIARD.UZE').write_bytes(with_globe_icon(t.make_uze('3D Billiards', 'Lee Weber', 2026, 0xA5, True), 0x38))
(sd_dir / 'UN_TOOL.UZE').write_bytes(t.make_uze('UzeNet Tool', 'Uzebox', 2026, 0x7E, False))
PY
        fi
    fi
fi

SD_DIR="$(cd "$SD_DIR" && pwd)"
CFG_FILE="$(mktemp /tmp/bl6-cuzebox-XXXXXX.cfg)"
# CUzeBox-EX mounts the directory containing the launched .hex file as the virtual SD card.
STAGED_HEX="$SD_DIR/.bl6-thin.hex"
cp -f "$HEX_PATH" "$STAGED_HEX"
trap 'rm -f "$CFG_FILE" "$STAGED_HEX"' EXIT

ESP_EN=$((1 - OFFLINE))
cat > "$CFG_FILE" <<EOF
SerialRoute="$ESP_EN"
SerialEspModel="$ESP_EN"
EspEmulationModel="$ESP_EN"
EspAtFirmwareProfile="2"
ResidentBootloader=0
MouseEnable=$USE_MOUSE
MouseTrapCursor=$USE_MOUSE
EOF

export CUZEBOX_BL6_PREFS_PATH="${CUZEBOX_BL6_PREFS_PATH:-/tmp/bl6-emu-prefs.bin}"
echo "Launching Bootloader 6 in CUzeBox-EX:"
echo "  HEX    : $HEX_PATH"
echo "  SD dir : $SD_DIR"
echo "  Prefs  : $CUZEBOX_BL6_PREFS_PATH"
echo "  ESP8266: $([[ $OFFLINE -eq 0 ]] && echo 'ON (UzeNet BL6-RPC @ 1.79 Mbaud)' || echo 'OFF (standalone AVR fallback)')"
echo "  Mouse  : $([[ $USE_MOUSE -eq 1 ]] && echo 'ON (SNES Mouse)' || echo 'OFF (Joypad; pass --mouse to enable)')"
if [[ -n "$UPDATER_URL" ]]; then
    export CUZEBOX_BL6_UPDATER_URL="$UPDATER_URL"
    echo "  Updater: $UPDATER_URL"
fi
echo "  Keys   : Up/Down=Browse  Left/Right=SD/NET  Select=Settings  A/Start=Run  X=Fav  Y=Filter  B=Back"

cd "$SD_DIR"
"$CUZEBOX" \
    --spm-boot-only \
    --fuse high=0xD2 \
    --config "$CFG_FILE" \
    "${EXTRA_ARGS[@]}" \
    "$STAGED_HEX"
