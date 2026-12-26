#!/usr/bin/env python3
"""Pass 68 regression: post-logo transition must blank before reusing ram_tiles[]."""
from pathlib import Path

root = Path(__file__).resolve().parents[1]
src = (root / 'TowerOfRubble.c').read_text()

intro_start = src.index('for(u8 frame=0;frame<TOR_DA_SEQUENCE_FRAMES;frame++)')
intro_end = src.index('/*\n\t * Cache the title', intro_start)
intro_tail = src[intro_start:intro_end]

required = ['TorClearScreenToRomBlank();', 'WaitVsync(1);', 'FadeOut(2,1);', 'TorAdpcmStop();']
for token in required:
    if token not in intro_tail:
        raise SystemExit(f'FAIL: missing post-logo {token}')

if 'TorClearD3thLogoRect();' in intro_tail:
    raise SystemExit('FAIL: post-logo path still only clears the logo rectangle')

order = [intro_tail.index(token) for token in required]
if order != sorted(order):
    raise SystemExit('FAIL: post-logo order must blank VRAM, retire it for one frame, fade, then stop audio')

preload_start = src.index('if(TorResourcesAvailable())\n\t\tTorPrepareTitleCache();')
if src.rfind('TorClearScreenToRomBlank();', intro_start, preload_start) < intro_start:
    raise SystemExit('FAIL: title preload can still run before a full ROM-blank screen')

final_block_start = src.index('if(GetVsyncCounter() < 120)', preload_start)
final_block_end = src.index('void PopulateStars()', final_block_start)
final_block = src[final_block_start:final_block_end]
if '#if TOR_BUILD_EX' not in final_block or 'TorClearScreenToRomBlank();' not in final_block:
    raise SystemExit('FAIL: EX does not finish the intro black on a safe ROM blank')
if 'FadeIn(1,0);' in final_block.split('#else', 1)[0]:
    raise SystemExit('FAIL: EX fades in before TitleScreenSetup draws the title')

print('PASS: pass68 fades/blanks logo before title preload reuses ram_tiles')
