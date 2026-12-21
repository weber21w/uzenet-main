#!/usr/bin/env bash
# Launch UzenetTube live inside cuzebox-ex against the local UMX1 server + Web Remote!
set -euo pipefail

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CUZEBOX="${CUZEBOX_BIN:-/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/cuzebox}"
MAX_CHUNK="${MAX_CHUNK:-248}" # Full-speed 248 B UMX1 chunks (~44.6 KB/s @ 1.79 Mbps)

cd "$DIR"
make -C avr >/dev/null

# Prepare isolated cuzebox-ex config with UzeNet v4 firmware + 128 KiB SPI RAM
EMU_DIR="$DIR/out/emu_run"
mkdir -p "$EMU_DIR"
cat > "$EMU_DIR/config.cfg" << 'EOF'
ResidentBootloader=0
SerialRoute="1"
EspEmulationModel="1"
EspAtFirmwareProfile="2"
Baud="115200"
UartProfile="1"
SpiRamPagesMode=0
EOF

echo "[UzenetTube] Starting UMX1 server (:8444, max_chunk=${MAX_CHUNK}B) + Web Remote (http://127.0.0.1:8080)..."
python3 "$DIR/umx_server.py" --host 127.0.0.1 --port 8444 --web-port 8080 --max-chunk "$MAX_CHUNK" &
SRV_PID=$!
trap 'kill $SRV_PID 2>/dev/null || true' EXIT
sleep 0.4

echo "[UzenetTube] Launching cuzebox-ex with avr/uzenettube.uze..."
echo "  SNES Controls: A = Play, X = Thumbnail, Y = Search Keyboard, Start = Pause, L/R = Seek, Select = Stop"
(cd "$EMU_DIR" && exec "$CUZEBOX" --config "$EMU_DIR/config.cfg" --no-update-check "$DIR/avr/uzenettube.uze")
