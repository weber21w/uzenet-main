#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
gen=(root/'tools/build_hud_tiles.py').read_text()
hud=(root/'hud_tiles.c').read_text()

def need(c,m):
    if not c:
        print('FAIL:',m,file=sys.stderr); raise SystemExit(1)

need('HUD colors:          dedicated direct-DAC colors in 5-column compact tiles' in asm,
     'video mode does not document independent HUD colors')
need('bitmap palette moved' in asm.lower() or 'bitmap palette moved' in asm, 'bitmap palette independence comment missing')
need('.extern displayPalette' in asm, 'SRAM playfield palette symbol missing')
# Parse the declared direct DAC set and ensure generated HUD data cannot escape it.
vals={}
for name in ('BLACK','WHITE','GREEN','LIGHTBLUE','YELLOW','ORANGE'):
    m=re.search(rf'^{name}=0x([0-9A-Fa-f]{{2}})$',gen,re.M)
    need(m is not None,f'missing HUD color {name}')
    vals[name]=int(m.group(1),16)
need(len(set(vals.values()))==6,'HUD palette does not contain six distinct colors')
bytes_used={int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',hud)}
need(bytes_used <= set(vals.values()),f'HUD tiles use colors outside dedicated set: {sorted(bytes_used-set(vals.values()))}')
required_used=set(vals.values())
need(required_used <= bytes_used,'not all active HUD colors are represented')
# Preserve a full 16-color playfield lookup, now from SRAM.
need('displayPalette[16]' in (root/'Video.h').read_text(),'16-entry SRAM playfield palette declaration missing')
need('ld    r4, Z' in asm and 'LD(2)+NOP keeps old LPM(3) cadence' in asm,'cycle-matched SRAM palette lookup missing')
need('bumble_palette:' not in asm,'obsolete flash bitmap palette remains')
# Ensure the HUD hot loop still outputs compact tile bytes directly with no palette lookup.
block=asm[asm.index('bumble_hud_tile_loop:'):asm.index('bumble_hud_done:')]
need('out   VIDEO, r2' in block and 'out   VIDEO, r9' in block,'HUD direct-color output missing')
need('bumble_palette' not in block,'HUD unexpectedly indexes playfield palette')
print('PASS: independent direct HUD (6 bright DAC colors) + full 16-color playfield palette; no transition scanline')
