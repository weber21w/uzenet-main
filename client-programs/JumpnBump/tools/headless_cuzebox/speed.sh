#!/bin/sh
# speed.sh <game.hex> <game.elf> [mode 0|1] [frames]
# mode 0: P0 idle, bots play; mode 1: pseudo-random P0 input.
# Prints how many game steps ran (100% = every 60 Hz field) and how many
# commits overran into the next active field (black field).
set -eu
lr=$(avr-nm "$2" | awk '/ m18_loading_raster$/{print "0x"$1}')
fr=${4:-3600}
"$(dirname "$0")/jnbsim" "$1" "$fr" "$lr" "${3:-0}" | tee /dev/stderr | grep "commit end" | tr ' ' '\n' |
 awk -F: -v fr="$fr" '$1~/^[0-9]+$/ {if($1>=36 && $1<204) bad+=$2; tot+=$2}
   END{printf "game steps %d/%d (%.1f%% of 60 Hz), black-field overruns %d\n", tot, fr, 100*tot/fr, bad+0}'
