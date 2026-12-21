#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
g++ -O2 -DSPC_NO_COPY_STATE_FUNCS=1 -include tools/spc_trace_hook.h \
    tools/spc_trace.cpp tools/vendor/snes_spc/snes_spc/SNES_SPC.cpp \
    tools/vendor/snes_spc/snes_spc/SNES_SPC_misc.cpp \
    tools/vendor/snes_spc/snes_spc/SNES_SPC_state.cpp \
    tools/vendor/snes_spc/snes_spc/SPC_DSP.cpp -o tools/spc_trace
mkdir -p tools/spc_traces
for f in data/music/spc/*.spc; do
    tools/spc_trace "$f" 180 > "tools/spc_traces/$(basename "$f" .spc).csv"
done
