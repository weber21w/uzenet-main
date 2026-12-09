#!/bin/sh
set -eu

if [ "$#" -lt 2 ] || [ "$#" -gt 3 ]; then
    echo "usage: $0 /path/to/ESP8266_NONOS_SDK 5|6 [UNTool_AT17_output_dir]" >&2
    exit 2
fi

SDK=$(cd "$1" && pwd)
MAP=$2
case "$MAP" in 5|6) ;; *) echo "SPI_SIZE_MAP must be 5 (2 MiB) or 6 (4 MiB)" >&2; exit 2;; esac
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
OUT=${3:-"$ROOT/../sdroot/ESP8266/AT17"}

python3 "$ROOT/verify_sdk_v3.py" "$SDK"
python3 "$ROOT/apply_overlay.py" "$SDK"

# Build the normal AT application with our extra user/*.c module.  The SDK's
# examples/at build already links libat + mbedTLS; this does not introduce a
# second TLS implementation.
make -C "$SDK/examples/at" clean
make -C "$SDK/examples/at" \
    COMPILE=gcc BOOT=new APP=1 SPI_SPEED=40 SPI_MODE=DIO SPI_SIZE_MAP="$MAP"

python3 "$ROOT/stage_sd.py" "$SDK" --map "$MAP" --output "$OUT"
echo "Done. Copy the ESP8266 directory containing AT17/ to the SD card."
