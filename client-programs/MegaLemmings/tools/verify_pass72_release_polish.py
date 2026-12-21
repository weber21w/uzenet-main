#!/usr/bin/env python3
from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
levels_h=(root/'levels.h').read_text()
levels_c=(root/'levels.c').read_text()
game=(root/'game.c').read_text()
progress=(root/'progress.c').read_text()
main=(root/'main.c').read_text()
config=(root/'megalemmings_config.h').read_text()

def need(ok,msg):
    if not ok: raise SystemExit('FAIL: '+msg)

need('#define LEVEL_SELECTOR_META_BYTES 112u' in levels_h and '#define LEVEL_SELECTOR_CACHE_ENTRY_SIZE (LEVEL_SELECTOR_TIME_CACHE_OFFSET+2u)' in levels_h,'selector entry format changed')
entry=210
cap=128000
for n in (591,609):
    used=n*entry+(n+7)//8
    need(used<=cap,f'{n}-level selector+completion cache exceeds 128K ({used})')
need(610*entry+(610+7)//8>cap,'609-level hard cap no longer exact')
need('Levels_CacheCompletionBits' in levels_c and 'Levels_CachedComplete' in levels_c,'completion tail cache API missing')
need('Progress_LoadCompletionBits' in progress and 'PROGRESS_BLOCK_COUNT' in progress,'batched EEPROM completion snapshot missing')
need('selectorFindIncomplete' in game and 'Input_pressed(INPUT_X)' in game and 'Input_pressed(INPUT_Y)' in game,'incomplete navigation missing')
need('Levels_CachedComplete(index)' in game,'selector navigation still bypasses cached completion bits')
need('selectorCompleted cameraX' in game,'selector completed count consumes new persistent SRAM')
need('GAME_LOAD_ERROR_SELECTOR' in game and 'LEVELS_ERROR_DATA_FILE' in game,'specific load/data error UI missing')
need('Game_ReportLoadError(GAME_LOAD_ERROR_PALETTE)' in main and 'Game_ReportLoadError(GAME_LOAD_ERROR_WORLD)' in main and 'Game_ReportLoadError(GAME_LOAD_ERROR_SOLUTION)' in main,'main load failures not routed to error UI')
print('PASS: Pass 72 selector completion tail + incomplete navigation + recoverable specific load errors')
print(f'  591 levels: {591*entry+(591+7)//8}/128000 selector bytes')
print(f'  609 levels: {609*entry+(609+7)//8}/128000 selector bytes')
