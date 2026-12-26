#!/usr/bin/env python3
"""Pass 66 regression: EX title map uses no persistent SRAM mirror."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
c = (root / 'TowerOfRubble.c').read_text()
h = (root / 'TowerOfRubble.h').read_text()

if 'static u8 tor_title_map_packed[TOR_TITLE_MAP_BYTES];' in c:
    raise SystemExit('FAIL: 300-byte title_map_packed SRAM cache still present')
if 'TorLoadTitleMapFromSd' in c:
    raise SystemExit('FAIL: obsolete title SRAM loader still present')
if 'static u8 TorReadTitleMapSector(void)' not in c:
    raise SystemExit('FAIL: direct title sector reader missing')

start = c.index('static void TorDrawTitleMap(void){')
end = c.index('static void TorClearScreenToRomBlank')
draw = c[start:end]
for token in ('ram_tiles[src++]', 'vram[i] = tile ? (u8)(tile+RAM_TILES_COUNT) : TorStarMapTile(i)', 'bit_count -= 5U'):
    if token not in draw:
        raise SystemExit(f'FAIL: title direct-vram decoder missing {token!r}')

setup_start = c.index('void TitleScreenSetup(){')
setup_end = c.index('static void TorBeginConfiguredGame', setup_start)
setup = c[setup_start:setup_end]
if not (setup.index('TorDrawTitleMap();') < setup.index('TorStartTitleMusic();')):
    raise SystemExit('FAIL: title SD read should happen before starting title ADPCM')

if 'no persistent AVR SRAM' not in h:
    raise SystemExit('FAIL: title map SRAM contract comment not updated')

print('PASS: pass66 title map decodes direct to vram with star blanks')
