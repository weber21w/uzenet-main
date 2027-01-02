#!/usr/bin/env python3
"""Fingerprint stock Mode 74 simulation, rendering and input-stream adapter."""
from pathlib import Path
import hashlib
ROOT=Path(__file__).resolve().parents[2]
h=hashlib.sha256()
for p in ['mode74/game/merge.c','mode74/game/merge.h','mode74/game/merge_avr.S','mode74/game/game-state.S','mode74/game/audio.c','mode74/game/audio.h','mode74/game/audio-assets.h','mode74/game/audio-waves.bin','mode74/game/assets.dat']:
 h.update((ROOT/p).read_bytes())
for p in ['mode74/nes/Game.c','mode74/nes/Game.h','mode74/nes/Cpu.c','mode74/nes/Native.inc','mode74/nes/Data.inc','mode74/nes/Renderer.c','mode74/game/main.c','mode74/game/network.c','mode74/game/network.h','mode74/game/hash.c','mode74/game/hash_avr.S','mode74/game/kconf.h','mode74/game/assets.h','mode74/game/tiles.bin']:
 h.update((ROOT/p).read_bytes())
(ROOT/'mode74/game/compat.h').write_text('#define QBERT_COMPAT_BYTES '+','.join(str(x) for x in h.digest()[:4])+'\n')
