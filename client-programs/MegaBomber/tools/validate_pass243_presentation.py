#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
main=(R/'main.c').read_text(); gui=(R/'gui.h').read_text(); boot=(R/'bootfs.c').read_text(); ph=(R/'previewstream.h').read_text(); pc=(R/'previewstream.c').read_text()
assert '#include "data/graphics/gui/guitiles.inc"' in main and 'guitiles_child.inc' not in main
assert 'DrawMenuSimpleRaw' not in gui and 'CHILD_GUI_FRAME_RAM_TILE' not in gui
assert 'SetMapTile(x,y,CURSORSTART);' in gui
assert 'BootFsProgress' not in boot and 'LOADING' not in boot
assert '#define RESULT_TROPHY_RAM_TILES 7U' in ph
assert 'TROPHY_SPI_BASE+(7U*64U)' in pc and '6U*64U' in pc
assert '0xff,6,0xff' in gui
assert 'AnimateResultTrophy' in gui and 'ResultTrophyFrame' in gui
assert 'if(!round_draw && RoundWinner(y) && s) s--;' in gui
print('PASS pass243: black fast-load, full child GUI, 30-tile result RAM layout, sequential trophy bounce')
