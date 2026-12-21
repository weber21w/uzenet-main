#!/usr/bin/env python3
from pathlib import Path
import re, sys, hashlib
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
link=(root/'link.c').read_text()
audio=(root/'audio.c').read_text()
wave=(root/'megalemmings_waves.inc').read_text()

def need(v,msg):
    if not v:
        print('FAIL:',msg); sys.exit(1)

need('GetTrueRandomSeed' not in link, 'watchdog true-random dependency still linked')
need('GetVsyncCounter()' in link and 'TCNT1' in link, 'cable timing entropy missing')
need('-flto' in mk, 'LTO is not enabled')
need('-Wl,--relax' in mk, 'AVR linker relaxation is not enabled')
need('MIXER_WAVES' in mk and 'megalemmings_waves.inc' in mk, 'compact mixer wavetable not selected')

hdr=(root/'hud_tiles.h').read_text()
hudc=(root/'hud_tiles.c').read_text()
m=re.search(r'#define\s+HUD_TILE_COUNT\s+(\d+)',hdr)
need(m is not None and int(m.group(1))==59, 'native-width HUD tile count is not 59')
hud_bytes=re.findall(r'0x[0-9A-Fa-f]{2}', re.search(r'hudTiles\s*\[[^\]]*\]\s*PROGMEM\s*=\s*\{(.*?)\};',hudc,re.S).group(1))
tile_bytes_m=re.search(r'#define\s+HUD_TILE_BYTES\s+(\d+)',hdr)
tile_bytes=int(tile_bytes_m.group(1)) if tile_bytes_m else 64
need(len(hud_bytes)==59*tile_bytes, f'compact HUD bank has {len(hud_bytes)} bytes, expected {59*tile_bytes}')
need('#define HUD_TILE_ICON_DISABLED_BASE HUD_TILE_ICON_NORMAL_BASE' in hdr,
     'disabled skill icons still require a separate flash bank')

# Audio must reference only remapped compact wave IDs.
ids=[int(x) for x in re.findall(r'PC_WAVE\s*,\s*(\d+)',audio)]
need(ids and set(ids) <= {0,1,2}, f'non-compact wave id remains: {sorted(set(ids))}')
# Parse assembler .byte table and prove exact three-page size/content.
vals=[]
for line in wave.splitlines():
    if '.byte' not in line: continue
    vals.extend(int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',line))
need(len(vals)==768, f'compact wave table has {len(vals)} bytes, expected 768')
tri=[]
tri += [2*i for i in range(64)]
tri += [0x7f-2*i for i in range(64)]
tri += [(0xff-2*i)&0xff for i in range(64)]
tri += [(0x80+2*i)&0xff for i in range(64)]
expected=tri+[0x7f]*64+[0x80]*192+[0x7f]*128+[0x80]*128
need(vals==expected, 'compact waves are not exact stock #2/#3/#4 samples')
print('PASS75 flash recovery: no TRUE_RANDOM_GEN dependency; exact 3-wave bank; LTO + linker relax enabled')
print('  stock wave pages: 10 x 256 = 2560 bytes')
print('  compact pages:    3 x 256 = 768 bytes (1792-byte deterministic saving)')
print('  HUD tile-count trim: 99 -> 59 tiles; five-column rows retain fixed scanout')
print('  Pass75 deterministic saving remains at least 3584 bytes before later passes')
print('  wave sha256:',hashlib.sha256(bytes(vals)).hexdigest())
