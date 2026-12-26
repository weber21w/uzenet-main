#!/usr/bin/env bash
set -euo pipefail
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CUZEBOX="${CUZEBOX_BIN:-/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/cuzebox}"

make -C "$DIR" >/dev/null
EMU_DIR="$DIR/out/emu_run"
mkdir -p "$EMU_DIR"
cat > "$EMU_DIR/config.cfg" << 'EOF'
ResidentBootloader=0
SerialRoute="1"
EspEmulationModel="1"
EspAtFirmwareProfile="2"
Baud="9600"
UartProfile="1"
SpiRamPagesMode=0
EOF

cd "$EMU_DIR"
exec "$CUZEBOX" --config "$EMU_DIR/config.cfg" --no-update-check "$DIR/uzemario16.uze"
