#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
ffmpeg -y -v error -i 'data/music/spc/03 Bomberman is Back!.spc' -t 24.5 \
    -ar 15180 -ac 1 -c:a pcm_s16le tools/audio_reference/title-spc.wav
ffmpeg -y -v error -i data/music/title.flac -ar 15180 -ac 1 \
    -c:a pcm_s16le tools/audio_reference/title-existing.wav
