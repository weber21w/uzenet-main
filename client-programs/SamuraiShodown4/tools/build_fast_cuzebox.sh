#!/bin/sh
# Build a test copy of CUzeBox whose paused headless loop wakes on API input
# (tools/cuzebox-wake-on-api.patch) into build/fast-emulator/src/cuzebox.
# The shared tools/CUzeboxEX binary is left alone. run_samsho4_tests.py uses
# the copy when it exists: each API command otherwise waits up to 5 ms.
set -e
cd "$(dirname "$0")/.."
src=../../tools/CUzeboxEX; out=build/fast-emulator/src
mkdir -p "$out"
rsync -a --delete --exclude=.git --exclude=_obj_ --exclude=cuzebox "$src/" "$out/"
patch -s -d "$out" -p1 < tools/cuzebox-wake-on-api.patch
make -s -C "$out" -j"$(nproc)"
echo "built $out/cuzebox"
