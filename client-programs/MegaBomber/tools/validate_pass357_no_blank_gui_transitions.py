#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
# Pause: no VSync between hiding sprites and loading/saving/drawing pause assets.
pause=g.split('void InGameMenu()',1)[1].split('static void DrawWinnerLabel',1)[0]
assert 'ram_tiles_limit=0;\n   WaitVsync(1);' not in pause
assert pause.index('HideSprites(0,MAX_SPRITES);') < pause.index('restore_tiles[restorepos++]=vram') < pause.index('RamifyFont(0,PAUSE_FONT_RAM_TILES);') < pause.index('DrawMenuRaw(10,11,9,3')
# Victory: persistent result RAM is prepared before blanking/switching the visible screen.
v=g.split('void VictoryMenu()',1)[1]
assert v.index('result_ok=ResultPrepareRam();') < v.index('SetTileTable(GuiTiles);') < v.index('FillScreen(BLANKT);') < v.index('DrawMenu(5,1,20,18);')
# Label preparation after landing must not reload result RAM or clear the screen.
post=v.split('if(result_ok && !round_draw)',1)[1]
label=post.split('while(true)',1)[0]
assert 'ResultPrepareLabels(round_draw);' in label
assert label.count('ResultPrepareRam()')==0
assert 'FillScreen(' not in label
print('PASS: pause and victory keep the previous/completed frame visible during asset preparation; WINNER/DRAW loading reuses the landed trophy/result panel without a blank frame')
