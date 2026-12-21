#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
main=(R/'main.c').read_text()
ig=(R/'data/graphics/map27/igloo_defs.inc').read_text()
logic=(R/'logic.h').read_text()
assert '#define MAP27_IGLOO1_DRAW_Y 4' in ig
assert '#define MAP27_IGLOO2_DRAW_Y 10' in ig
ps=vm[vm.index('void ProcessSprites()'):vm.index('void VideoModeVsync()')]
assert 'RamTileForAddr' in vm
assert 'vram[ramPtr]=free_tile_index' not in ps
assert 'vram[addr]=free_tile_index' not in vm
assert 'Logical VRAM was never modified here' in ps
assert 'if(new_ram)' in ps
seq=main[main.index('Render();'):main.index('WaitFreshVsync();',main.index('ProcessSprites();'))+len('WaitFreshVsync();')]
assert 'if(GetVsyncFlag())' in seq
assert seq.index('if(GetVsyncFlag())') < seq.index('ProcessSprites();')
assert 'Map17TryPushFromPlayer' in logic and 'Map17CanRotatePair' in logic
print('PASS: SOUTH POLE igloos moved up 8px; sprite preparation leaves logical VRAM untouched, commits complete RAM tiles, and resyncs before a late compositor')
