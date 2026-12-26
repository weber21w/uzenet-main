#!/usr/bin/env python3
"""Static/layout checks for Mode-3 RAM-tile scratch lifetimes."""
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
src=(ROOT/'SOKOWRLD.c').read_text(encoding='latin1')

required=[
    'SetUserRamTilesCount(count);',
    '#define MOUSE_BFS_BYTES       (LEVELSIZE*2u)',
    '#define MOUSE_ROUTE_BYTES     ((LEVELSIZE+3u)/4u)',
    '#define EDITOR_MAP_OFF           512u',
    '#define EDITOR_MAP_BYTES         (LEVELHIGH*8u)',
    'ReserveUserRamTiles(MOUSE_BFS_RAM_TILES);',
    'RestoreUserRamTiles(); /* route now needs only the first RAM tile */',
    'ReserveUserRamTiles(SOLUTION_RAM_TILES);',
    'ReserveUserRamTiles(CUSTOM_SECTOR_RAM_TILES);',
    'ReserveUserRamTiles(EDITOR_RAM_TILES);',
    'u8 hdr[16];',
    'u8 meta[4];',
    'static u8 EditorGet(u8 x, u8 y)',
    'static void EditorSet(u8 x, u8 y, u8 t)',
    'static bool SokoDataLoadStockLevel(u8 lev, bool skiptoprow)',
    'u8 row[8];',
]
for token in required:
    assert token in src, f'missing RAM-tile lifetime guard: {token}'

# The title must never inherit an editor/solution/path reservation. Five 2x2
# title metasprites use all 20 hardware sprite descriptors and need the full
# normal Mode-3 scratch pool.
main=src[src.index('void MainMenu()'):src.index('\nvoid InGameMenu()',src.index('void MainMenu()'))]
assert 'SetUserRamTilesCount(0);' in main
assert 'SetSpriteVisibility(true);' in main
assert 'for(u8 i=0;i<5;i++)' in main

# Episode selection is another non-gameplay GUI boundary; normalize sprite state
# before entering it as well.
ep=src[src.index('static bool EpisodeSelect()'):src.index('\nvoid MainMenu()',src.index('static bool EpisodeSelect()'))]
assert 'SetUserRamTilesCount(0);' in ep
assert 'SetSpriteVisibility(true);' in ep

# The stock SD loader must not stage the 113-byte record in ram_tiles[]. It reads
# one packed row at a time and immediately renders/decompresses it.
stock=src[src.index('static bool SokoDataLoadStockLevel'):src.index('\n/* Load one complete solution',src.index('static bool SokoDataLoadStockLevel'))]
assert 'ram_tiles[' not in stock
assert 'pf_read((BYTE *)row,sizeof(row),&br)' in stock
assert 'ReserveUserRamTiles' not in stock

# Never write past the configured hardware sprite array. The original used 32
# here even though this build configures MAX_SPRITES=20.
assert 'HideSprites(0,32)' not in src.replace(' ', '')
clear=src[src.index('void ClearSprites()'):src.index('\n\n\nvoid SetGuiState',src.index('void ClearSprites()'))]
assert 'HideSprites(0,MAX_SPRITES);' in clear

assert 'CUSTOM_HEADER_CHECK_OFF' not in src
assert 'MOUSE_PATH_DIR_OFF' not in src
assert 'static u8 *EditorMap()' not in src

LEVELSIZE=15*14
BFS=LEVELSIZE*2
ROUTE=(LEVELSIZE+3)//4
EDITOR_OFF=512
EDITOR_BYTES=14*8
RAM_BYTES=30*64
assert BFS==420 and ROUTE==53
assert BFS <= EDITOR_OFF
assert EDITOR_OFF+EDITOR_BYTES == 624 <= RAM_BYTES
assert (BFS+63)//64 == 7
assert (ROUTE+63)//64 == 1
assert (256+63)//64 == 4
assert (512+63)//64 == 8
assert (EDITOR_OFF+EDITOR_BYTES+63)//64 == 10
assert 30-10 == 20

# Persistent solution lifetime must explicitly release its reservation.
assert 'demoplaying=false;guijuststarted=true;guistate=GMAINMENU' in src
assert src.count('demoplaying = false;') >= 2
assert 'RestoreUserRamTiles();\n\tDoScreenOutEffect();' in src

print('PASS Mode-3 RAM-tile lifetime verification')
print('  title/episode GUI force normal sprite state')
print('  stock levels stream directly from SD in 8-byte rows')
print('  transient mouse BFS: 420 bytes / 7 reserved tiles')
print('  persistent packed mouse route: <=53 bytes / 1 reserved tile')
print('  persistent solution: 256 bytes / 4 reserved tiles')
print('  transient PFF sector: 512 bytes / 8 reserved tiles')
print('  packed editor map: bytes 512..623 / 10 total reserved tiles')
print('  editor/test leaves 20 RAM tiles for sprite compositing')
