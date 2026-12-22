#!/usr/bin/env bash
# Build MARQUEE.UZE and play it in cuzebox-ex. The emulator's coprocessor copy
# must carry Marquee's raster ops (BILLBOARD_Z, TEX_COLUMNS, ...): point
# CUZEBOX at a build whose third_party/uzenet matches custom-firmware.
#   D-pad move/turn, B fire, A/Y next/previous weapon.
set -euo pipefail
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CUZEBOX="${CUZEBOX:-$HOME/dev/worktrees/cuzebox-marquee/cuzebox}"
make -C "$DIR" >/dev/null
RUN="$DIR/build/sd"                 # the SD card is the ROM's own folder
mkdir -p "$RUN"
cp "$DIR/build/MARQUEE.UZE" "$RUN/"
[ -f "$RUN/config.cfg" ] || printf 'EspEmulationModel="1"\nEspAtFirmwareProfile="2"\nSerialRoute="1"\n' > "$RUN/config.cfg"
cd "$RUN" && exec "$CUZEBOX" --config "$RUN/config.cfg" --no-update-check "$RUN/MARQUEE.UZE"
