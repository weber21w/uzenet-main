#!/bin/bash
cd "$(dirname "$0")"

INPUT="$1"
OUTPUT="$2"
SAMPLE_RATE="${3:-16000}"
BIT_DEPTH="${4:-8}"
NUM_CHANNELS="${5:-1}"
GAIN_LEVEL="${6:-0}"

if [ -z "$INPUT" ]; then
  echo 'ERROR: requires input file'
  exit 1
fi

if [ -z "$OUTPUT" ]; then
  echo 'ERROR: requires output file'
  exit 1
fi

ENCODING=$( [ "$BIT_DEPTH" -eq 8 ] && echo unsigned || echo signed )

# Render to WAV file(this creates  "${INPUT}.wav")
openmpt123 --quiet --render --force --gain ${GAIN_LEVEL} --channels ${NUM_CHANNELS} --samplerate ${SAMPLE_RATE} "$INPUT"

if [ ! -s "${INPUT}.wav" ]; then
  echo "ERROR: Failed to create WAV file with openmpt123"
  exit 1
fi

#mv "${INPUT}.wav"
#exit

# Convert WAV to raw PCM
sox "${INPUT}.wav" -t raw -e "$ENCODING" -b "$BIT_DEPTH" -c "$NUM_CHANNELS" -r "$SAMPLE_RATE" "$OUTPUT"

rm -f "${INPUT}.wav"
