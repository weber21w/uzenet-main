#!/bin/bash
cd "$(dirname "$0")"

SMP_FILE="$1"
OUTPUT_FILE="$2"
VOLUME_PERCENT="${3:-100}"  # Default to 100% if no value is provided
TRIM_LEADING="$4" #optional, trim number of output samples from the beginning
TRIM_TRAILING="$5" #optional, trim number of output samples from the end

if [ -z "$SMP_FILE" ] || [ -z "$OUTPUT_FILE" ]; then
    echo 'ERROR: requires [INPUT.SMP] [OUTPUT.RAW]'
    exit 1
fi

if [ ! -f "$SMP_FILE" ]; then
    echo "ERROR: failed to open [$SMP_FILE]"
    exit 1
fi

# Validate VOLUME_PERCENT (should be a positive integer)
if ! [[ "$VOLUME_PERCENT" =~ ^[0-9]+$ ]] || (( VOLUME_PERCENT < 1 )); then
    echo "ERROR: VOLUME_PERCENT must be a positive integer"
    exit 1
fi

# Initialize variables to track previous byte
prev_byte=""

# Convert input to hex, then to binary, and apply volume scaling
xxd -p -c 2 "$SMP_FILE" | awk '
function hex2dec(h) {
    return strtonum("0x" h)
}
length($0)==4 {
    lo = substr($0,1,2)
    hi = substr($0,3,2)
    val = (hex2dec(hi) * 256) + hex2dec(lo)
    if (val >= 32768) val -= 65536
    # Scale the magnitude of the value, preserving the sign
    abs_val = (val < 0) ? -val : val
    scaled_val = int(abs_val * '"$VOLUME_PERCENT"' / 100)
    
    # Ensure the scaled value does not exceed the original range of [-32768, 32767]
    if (scaled_val > 32767) scaled_val = 32767
    if (scaled_val < 0) scaled_val = 0
    
    # Restore the sign and scale to 8-bit output
    if (val < 0) scaled_val = -scaled_val
    volume_scaled = int((scaled_val + 32768) * 255 / 65535)
    if (volume_scaled < 0) volume_scaled = 0
    if (volume_scaled > 255) volume_scaled = 255
    printf("%02x\n", volume_scaled)
}
' | xxd -r -p > "$OUTPUT_FILE"

FILE_SIZE=$(stat -c %s "$OUTPUT_FILE")

if [ ! -z "$TRIM_LEADING" ]; then
        BYTES_TO_KEEP=$((FILE_SIZE - TRIM_LEADING))
        dd if="$OUTPUT_FILE" of="$OUTPUT_FILE.new" bs=1 skip="$TRIM_LEADING" status=none 2>/dev/null
	mv "$OUTPUT_FILE.new" "$OUTPUT_FILE"
        #echo "$RES" > "$OUTPUT_FILE"
	FILE_SIZE=$(stat -c %s "$OUTPUT_FILE")
fi

if [ ! -z "$TRIM_TRAILING" ]; then
        BYTES_TO_KEEP=$((FILE_SIZE - TRIM_TRAILING))
        dd if="$OUTPUT_FILE" of="$OUTPUT_FILE.new" bs=1 count="$BYTES_TO_KEEP" status=none 2>/dev/null
	mv "$OUTPUT_FILE.new" "$OUTPUT_FILE"
        #echo "$RES" > "$OUTPUT_FILE"
        FILE_SIZE=$(stat -c %s "$OUTPUT_FILE")
fi
echo "Output $FILE_SIZE bytes to [$OUTPUT_FILE]"
