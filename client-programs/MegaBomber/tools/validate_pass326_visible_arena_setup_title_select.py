#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
ar=(R/'arena_layout.h').read_text()
core=(R/'kernel/videoMode3/videoMode3core.s').read_text()
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
rm=(R/'rendermisc.h').read_text()
gui=(R/'gui.h').read_text()
st=(R/'tools/build_setup_template.py').read_text()
intro=(R/'intro_main.c').read_text()

render=(R/'render.h').read_text()
assert 'if(draw_y < 0)' not in render
assert 'y >= (SCREEN_TILES_V*TILE_HEIGHT)' in render
assert 'if(wy>=VRAM_TILES_V) continue;' in vm and 'if(wx>=VRAM_TILES_H) continue;' in vm
assert '#define ARENA_START_Y 0' in ar
assert '#define ARENA_END_Y (ARENA_START_Y+((ARENA_H-1)*2))' in ar
assert 'mb_skip_status_row' not in core
assert 'wy=(unsigned char)(by+y);' in vm
assert '(guistate?0:1)' not in vm
assert 'u8 ty=(u8)(y>>3);' in rm
assert 'BlankCursor(6,16,2,4);' in gui and 'BlankCursor(15,16,2,4);' in gui
assert 'DrawCursor(6,16+(cursorpos-6));' in gui
assert '(8,16,"1P ")' in st and '(8,19,"4P ")' in st
assert 'MbAdpcmTriggerSfx(MB_SFX_SELECT,255U,true);' in intro
assert 'while(MbAdpcmSfxBusy()) WaitVsync(1);' in intro
print('PASS: pass326 title SELECT waits, setup cursor stays inside frame, and 30x22 arena maps directly to rows 0..21')
