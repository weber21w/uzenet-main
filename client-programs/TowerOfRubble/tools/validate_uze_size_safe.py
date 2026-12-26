#!/usr/bin/env python3
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
mk = (root/'default'/'Makefile').read_text()
c = (root/'TowerOfRubble.c').read_text()
h = (root/'TowerOfRubble.h').read_text()
cfg = (root/'data'/'sd-resource-gen.cfg').read_text()

bad = [s for s in ('-flto','-mcall-prologues','--relax') if s in mk]
if bad:
    raise SystemExit('unsafe size flags present: ' + ', '.join(bad))

if 'const u8 star_map[]' in h or 'const u8 ground_map[]' in h:
    raise SystemExit('legacy 1920-byte background tables still present')
if 'TorStarMapTile' not in c or 'TorGroundMapTile' not in c:
    raise SystemExit('compact background restore helpers missing')
if 'pgm_read_byte(&star_map[' in c or 'pgm_read_byte(&ground_map[' in c:
    raise SystemExit('legacy background table read remains')

# Exact original visible star occupancy remains in only 90 flash bytes.
m = re.search(r'static const u8 tor_star_mask\[90\] PROGMEM = \{(.*?)\};', c, re.S)
if not m:
    raise SystemExit('90-byte original-position star mask missing')
mask = [int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})', m.group(1))]
if len(mask) != 90 or sum(v.bit_count() for v in mask) != 241:
    raise SystemExit('star occupancy mask changed')

# Title is an external one-sector asset decoded directly into vram[].
if '../data/inc/tiles.inc,0,0,0,NULL,' in cfg:
    raise SystemExit('title map accidentally re-entered dconvert resource list')
if 'static u8 tor_title_map_packed[TOR_TITLE_MAP_BYTES];' in c:
    raise SystemExit('obsolete 300-byte title SRAM cache still present')
if 'TorReadTitleMapSector' not in c or 'ram_tiles[src++]' not in c:
    raise SystemExit('direct title SD-sector-to-vram redraw missing')
if 'TOR_SPI_TITLE_MAP_ADDR' in h or 'TOR_SPI_TITLE_MAP_ADDR' in c:
    raise SystemExit('obsolete title SPI cache still present')
if 'TOR_TITLE_MAP_BYTES == 300U' not in h or 'TOR_TITLE_MAP_TILES == 480U' not in h:
    raise SystemExit('title packed-size contract missing')

# The EX image intentionally uses the smaller/stable frame-bank mixer again.
# The pass63 scanline mixer was larger and produced corrupted audio on hardware.
if 'soundMixerCustom.o' not in mk or 'soundMixerSpiRamAdpcm.o' in mk:
    raise SystemExit('EX is not using the stable frame-bank mixer')
if '-DSOUND_MIXER=0 -DNO_CHANNELS=1' not in mk:
    raise SystemExit('EX stable mixer flags missing')
if 'uzeboxVideoEngineEx.o' not in mk or 'tor_spiram_restore.o' not in mk:
    raise SystemExit('EX Mode 3 SPI restore path missing')
if 'TorAdpcmMixInactiveBank();' not in c:
    raise SystemExit('foreground ADPCM bank refill call missing')
if 'TorSpiRamReadWindowed' not in c:
    raise SystemExit('logo/title SPI read wrapper missing')

# Logo remains external and the screen is fully blanked before ram_tiles[] reuse.
if '#include "data/inc/da-logo-f' in c:
    raise SystemExit('logo frames returned to AVR flash')
if 'FadeOut(2,1);' not in c or 'TorClearScreenToRomBlank();' not in c:
    raise SystemExit('post-logo full-screen fade/blank teardown missing')

print('PASS: .uze-safe source architecture')
print('  unsafe compiler/linker size flags: absent')
print('  1920-byte raw star/ground maps: absent')
print('  exact star occupancy: 90-byte bitmap')
print('  exact title redraw: direct SD sector -> vram[], zero persistent SRAM')
print('  EX audio: stable frame-bank ADPCM mixer')
print('  EX video restore: SPI-backed Mode 3 restore list')
