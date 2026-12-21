#!/usr/bin/env python3
from pathlib import Path
import hashlib,re,sys
root=Path(__file__).resolve().parents[1]
hdr=(root/'hud_tiles.h').read_text()
hud=(root/'hud_tiles.c').read_text()
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
builder=(root/'tools/build_hud_tiles.py').read_text()

def need(ok,msg):
    if not ok:
        print('FAIL:',msg); sys.exit(1)

def macro(name):
    m=re.search(r'#define\s+'+re.escape(name)+r'\s+(\d+)',hdr)
    return int(m.group(1)) if m else None

need(macro('HUD_TILE_COUNT')==59,'native-width HUD tile count is not 59')
need(macro('HUD_TILE_SOURCE_COLS')==5,'HUD source column count is not 5')
need(macro('HUD_TILE_BYTES')==40,'HUD tile stride is not 40 bytes')
m=re.search(r'hudTiles\s*\[[^\]]*\]\s*PROGMEM\s*=\s*\{(.*?)\};',hud,re.S)
need(m is not None,'HUD initializer missing')
vals=bytes(int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',m.group(1)))
need(len(vals)==59*40,f'HUD bank is {len(vals)} bytes, expected 2360')

# The fixed renderer emits source columns 0,0,1,2,3,4,4,4. Check the exact
# output schedule rather than merely looking for a new stride constant.
loop=asm[asm.index('bumble_hud_tile_loop:'):asm.index('bumble_hud_done:')]
outs=re.findall(r'out\s+VIDEO,\s*(r\d+)\s*/\* Pixel [0-7]',loop)
need(outs==['r2','r2','r3','r4','r6','r9','r9','r9'],f'bad HUD output mapping: {outs}')
need('ldi   r16, 40' in asm and 'mul   r20, r14' in loop,'40-byte HUD stride not active')
need('WAIT  r16, (HUD_HCENTER_CYCLES - 10)' in asm,'first-pixel phase compensation missing')
need('row * 5' in asm,'five-byte HUD row stride missing')
need('HUD_GROUPS=((0,1),(2,),(3,),(4,),(5,6,7))' in builder,'generator grouping changed')

# Every source row remains direct DAC data; no palette lookup, SPI read, or
# data-dependent branch was added to the six-clock active pixel path.
need('SpiRam' not in loop and 'SR_DR' not in loop,'HUD active path touches SPI')
need(not re.search(r'br(?:eq|ne|cc|cs|lt|ge|lo|sh)\s+.*Pixel',loop),'data-dependent pixel branch detected')

print('PASS compact HUD: 59 x 40 = 2360 flash bytes')
print('  Pass76 HUD: 4544 bytes')
print('  deterministic saving from the old 4544-byte bank: 2184 bytes')
print('  physical output remains 224x16 at six clocks/pixel')
print('  source-column expansion: 0,0,1,2,3,4,4,4')
print('  compact HUD sha256:',hashlib.sha256(vals).hexdigest())
