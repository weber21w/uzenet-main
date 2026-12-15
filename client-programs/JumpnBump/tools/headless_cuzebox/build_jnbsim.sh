#!/bin/sh
# Build the headless Jump'n Bump timing harness from upstream CUzeBox.
#   ./build_jnbsim.sh [cuzebox-source-dir]
# Needs only a host C compiler (no SDL): the harness drives cu_avr directly.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src=${1:-$here/cuzebox}
[ -d "$src" ] || git clone --depth 1 https://github.com/Jubatian/cuzebox "$src"
cd "$src"
patch -p1 -N < "$here/cuzebox_profile_hooks.patch" || true
mkdir -p stub/SDL2 && echo "/* headless stub */" > stub/SDL2/SDL.h
cp "$here/jnbsim.c" .
cc -O2 -w -Istub -o "$here/jnbsim" jnbsim.c cu_avr.c cu_avrc.c cu_avrfg.c cu_ctr.c \
   cu_hfile.c cu_spi.c cu_spir.c cu_spisd.c cu_vfat.c filesys.c
echo "built $here/jnbsim"
