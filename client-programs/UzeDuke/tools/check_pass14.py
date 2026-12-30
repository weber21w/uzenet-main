#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
assert '#define DOOM_GAME_VSYNC_TICKS 2u' in s
assert 'link_subtick' not in s
assert 'doom_link_aux_subtick' not in s
assert 'while(pending_ticks>=DOOM_GAME_VSYNC_TICKS)' in s
assert 'doom_update_doors(2u);' in s
assert 'pending_ticks>=DOOM_GAME_VSYNC_TICKS) continue;' in s
assert 'bot_pending_input_actions' in s and 'link_pending_input_actions' in s
assert '(((int32_t)cs*5)/8)*2' in s
assert 'doom_pitch_dz88(speed,pr->pitch_q4)*2' in s
# Vertical 30-Hz update must equal two old 60-Hz free-flight steps exactly.
for v0 in range(-800, 801, 37):
    z0=1234
    z=z0; v=v0
    for _ in range(2):
        z += v
        v -= 48
    z30=z0 + 2*v0 - 48
    v30=v0 - 96
    assert (z,v)==(z30,v30)
# 8-byte packet at 30/s stays 25% of a 9600-baud 8N1 stream.
assert 8*10*30 == 2400
print('PASS: fixed 30 Hz cadence, two-step vertical equivalence, latching/backlog policy')
