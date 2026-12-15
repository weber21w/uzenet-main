#!/bin/bash
cd $(dirname $0)

INPUT="$1"
OUTPUT="$2"
ACT_PALETTE="$3"
SRC_COLOR=$(echo "$4" | tr [:lower:] [:upper:]) #optional color replace: ie. 000000
DST_COLOR=$(echo "$5" | tr [:lower:] [:upper:]) #optional color replace: ie. ff24da

if [ -z "$INPUT" ]; then echo 'ERROR: requires input file'; exit 1; fi
if [ -z "$OUTPUT" ]; then echo 'ERROR: requires output file'; exit 1; fi

if [ -z "$ACT_PALETTE" ]; then ACT_PALETTE="../../../gfx/uzebox.act"; fi

# Check files
if [ ! -f "$INPUT" ]; then echo "Error: Input file not found"; exit 1; fi
if [ ! -f "$ACT_PALETTE" ]; then echo "Error: Palette file not found"; exit 1; fi

# Convert .ACT palette to PNG format (required for -remap)
convert -size 256x1 -depth 8 rgb:"$ACT_PALETTE" +matte PNG24:palette.png

# Convert image using the Uzebox ACT palette, no dithering
if [ -z "$SRC_COLOR" ] || [ -z "$DST_COLOR" ]
then
	convert "$INPUT" +dither -remap palette.png "$OUTPUT"
else
	if [ -z "$SRC_COLOR" ] || [ -z "$DST_COLOR" ]; then echo 'ERROR: must specify both SRC and DST colors for replacement'; exit 1; fi
	convert "$INPUT" -fuzz 1% -fill "#${DST_COLOR}" -opaque "#${SRC_COLOR}" +dither -remap "$UZEBOX_ACT" "$OUTPUT"
fi
rm "palette.png"

echo "Converted $INPUT → $OUTPUT using Uzebox palette from $ACT_PALETTE"
