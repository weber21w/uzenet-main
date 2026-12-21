#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
game=(root/'game.c').read_text()
main=(root/'main.c').read_text()
world=(root/'world.c').read_text()
levels=(root/'levels.c').read_text()
data=(root/'datafile.c').read_text()

def need(v,m):
    if not v: raise SystemExit('FAIL: '+m)

need('PSTR("PUZZLES")' not in game and 'PSTR("SOLO LEVELS")' not in game and 'PSTR("SOLO")' in game,
     'release title UI was not simplified to SOLO')
need('Game_LoadScratch()' in main and 'Game_LoadScratchBytes()' in main,
     'AVR main is not lending the disposable game-work union to level loading')
need('World_LoadLevelBuffered(' in main and 'Levels_GetStreamTable(level,scratch)' in world,
     'buffered resident-world path or one-shot descriptor table is missing')
need('w->r.input=scratch+LEVEL_STREAM_TABLE_BYTES+sizeof(*w)' in world and 'Levels_StreamRead(' in world,
     'world RLE input is not using the large borrowed block buffer')
need('512u-(u16)(DataFile_Position()&511u)' in levels,
     'stream refill is not capped at an SD-sector boundary')
need('u32 base=off&~15UL' in data and 'fatCacheBase' in data and
     'dataScratch+(u8)(off-base)' in data,
     '16-byte FAT-entry batching is missing')
need('Game_Reset();\n    worldLoadPending=0;' in game,
     'borrowed game-work union is not reset before gameplay')
for fn in ('test.c','replay_probe.c','replay_trace.c'):
    t=(root/'host'/fn).read_text()
    need('World_LoadLevelBuffered(' in t and 'loadScratch' in t,
         f'host/{fn} is not validating the buffered hardware load path')
print('PASS: Pass 86 hardware level-stream path')
print('  title: SOLO only; puzzle-count line removed')
print('  streams: four descriptors and decompressor context in borrowed workspace')
print('  SD: refills stop at sector boundaries; FAT links cached 16 bytes at a time')
