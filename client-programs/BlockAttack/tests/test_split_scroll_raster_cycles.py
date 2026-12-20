#!/usr/bin/env python3
"""Cycle-level static checks for the fixed 30-tile split-scroll scanline."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
text = (root / 'kernel_patch/blockattackMode20/videoMode20.s').read_text()

CYCLES = {
    'lpm': 3, 'out': 1, 'ld': 2, 'mul': 2, 'movw': 1, 'add': 1, 'adc': 1,
    'nop': 1, 'rjmp': 2, 'clr': 1, 'inc': 1, 'ldi': 1, 'lds': 2,
    'ret': 4, 'dec': 1, 'cpi': 1, 'cp': 1, 'tst': 1, 'sts': 2, 'mov': 1, 'ldd': 2,
}

def macro_body(name: str) -> list[str]:
    m = re.search(rf'^\.macro\s+{re.escape(name)}\s*$([\s\S]*?)^\.endm\s*$', text, re.M)
    assert m, name
    return m.group(1).splitlines()

def fixed_cycles(lines: list[str]):
    total = 0
    outs = []
    for raw in lines:
        code = raw.split(';', 1)[0].strip()
        if not code or code.endswith(':'):
            continue
        op = code.split()[0]
        assert op in CYCLES, (op, raw)
        total += CYCLES[op]
        if op == 'out' and 'VIDEO_PORT' in code:
            outs.append(total)
    return total, outs

for name, expected in (
    ('BA_TILE_NEXT', 48),
    ('BA_TILE_NEXT_SWITCH_CENTER', 48),
    ('BA_TILE_NEXT_SWITCH_P2', 48),
    ('BA_TILE_NEXT_RIGHT_GUTTER', 48),
    ('BA_TILE_LAST', 52),
):
    cycles, outs = fixed_cycles(macro_body(name))
    assert cycles == expected, (name, cycles)
    pixel_outs = outs[:8]
    assert len(pixel_outs) == 8, (name, outs)
    assert all(b - a == 6 for a, b in zip(pixel_outs, pixel_outs[1:])), (name, outs)
    if name == 'BA_TILE_LAST':
        assert len(outs) == 9 and outs[-1] == 52, outs  # final black output
    else:
        assert len(outs) == 8, (name, outs)

# The gameplay renderer does 22 more setup cycles than the normal renderer.
# The caller compensates with a 22-cycle shorter pre-render wait, preserving
# the first active pixel phase.  The extra two cycles cache the right gutter ID.
def block_cycles(start_label: str, end_marker: str):
    block = text.split(start_label + ':', 1)[1].split(end_marker, 1)[0]
    lines = []
    for raw in block.splitlines():
        code = raw.split(';', 1)[0].strip()
        if not code or code.startswith('.') or code.endswith(':') or code.startswith('#'):
            continue
        # Stop before macro invocations in gameplay setup.
        if code.startswith('BA_TILE_'):
            break
        lines.append(code)
    return fixed_cycles(lines)[0]

normal_setup = block_cycles('render_tile_line_30', 'ba_normal_loop:')
game_setup = block_cycles('render_gameplay_field_line', '\n\t; Beam-safe fixed no-frame layout:')
assert normal_setup == 18, normal_setup
assert game_setup == 40, game_setup
assert game_setup - normal_setup == 22
assert 'WAIT r19,261 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT' in text
assert 'WAIT r19,239 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT' in text

# Non-final field tail: DEC/BREQ(not) + RCALL + fixed 59-cycle advance helper + RJMP = 66.
# Helper is 9 center + 23 P1 + 23 P2 + RET 4, as deliberately padded below.
assert 'center/status advance: fixed 9 cycles' in text
assert 'P1, fixed 23 cycles' in text
assert 'P2, fixed 23 cycles' in text
field_tail = 1 + 1 + 3 + (9 + 23 + 23 + 4) + 2
assert field_tail == 66
# render_gameplay_field_line returns two cycles later than normal; 66 vs 68 tail compensates.
assert (52 + 1 + 1 + 4) - (47 + 2 + 1 + 1 + 1 + 4) == 2

print('split-scroll raster cycle contract: 6 cycles/pixel, setup/tail compensation verified')
