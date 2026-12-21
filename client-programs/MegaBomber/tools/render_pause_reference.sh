#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
ffmpeg -y -v error -i 'data/music/spc/99 Pause.spc' -t 1.4 \
    -ar 15180 -ac 1 -c:a pcm_s16le tools/audio_reference/pause-spc.wav
g++ -O2 -DSPC_NO_COPY_STATE_FUNCS=1 -include tools/spc_trace_hook.h \
    tools/spc_trace.cpp tools/vendor/snes_spc/snes_spc/SNES_SPC.cpp \
    tools/vendor/snes_spc/snes_spc/SNES_SPC_misc.cpp \
    tools/vendor/snes_spc/snes_spc/SNES_SPC_state.cpp \
    tools/vendor/snes_spc/snes_spc/SPC_DSP.cpp -o tools/spc_trace
tools/spc_trace 'data/music/spc/99 Pause.spc' 2 tools/audio_reference/pause-voice0.raw 254 > tools/spc_traces/'99 Pause.csv'
tools/spc_trace 'data/music/spc/99 Pause.spc' 2 tools/audio_reference/pause-voice2.raw 251 > /dev/null
tools/spc_trace 'data/music/spc/99 Pause.spc' 2 tools/audio_reference/pause-mix.raw 250 > /dev/null
# Only the two pause voices belong in the effect; omit the brief underlying
# game-instrument key-ons retained in the snapshot.
ffmpeg -y -v error -f s16le -ar 32000 -ac 2 -i tools/audio_reference/pause-mix.raw \
    -t 1.4 -ar 15180 -ac 1 -c:a pcm_s16le data/sfx/pause.wav
cp data/sfx/pause.wav tools/audio_reference/pause.wav
