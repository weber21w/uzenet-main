#!/usr/bin/env python3
from pathlib import Path
import re,sys
root=Path(__file__).resolve().parents[1]
c=(root/'gfx/uos_gfx.c').read_text(); h=(root/'gfx/uos_gfx.h').read_text(); d=(root/'desktop.c').read_text()
display=(root/'uos_display.h').read_text(); mode_h=(root/'videoModeUzeOS/videoModeUzeOS.h').read_text()
required=['UosGfxClear','UosGfxSetPixel','UosGfxHLine','UosGfxVLine','UosGfxLine','UosGfxFillRect','UosGfxFrameRect','UosGfxInvertRect','UosGfxPatternRect','UosGfxDrawString','UosGfxMeasureString','UosGfxBlitP']
missing=[x for x in required if x not in h or x not in c]
if missing: print('FAIL: missing graphics API:',', '.join(missing)); sys.exit(1)
assert not re.search(r'\bSpiRam(?:Read|Write)U8\s*\(',c)
assert 'row_cache[UZEOS_FB_STRIDE]' in c and 'Row-major text rendering' in c
assert 'UosGfxPatternRect(&desktop,desktop_pattern);' in d
assert 'draw_menu_bar();' in d
# Window server owns all movable desktop content; base desktop has no baked window.
assert 'draw_window(' not in d
for macro,value in [('UZEOS_SCREEN_W','376'),('UZEOS_SCREEN_H','160'),('UZEOS_FB_STRIDE','47')]:
    assert re.search(rf'^#define\s+{macro}\s+{value}\b',display,re.M),macro
assert '#include "uos_display.h"' in mode_h and '#include "uos_display.h"' in h and '#include "uos_display.h"' in d
assert not re.search(r'^\s*#\s*include\s*[<"](?:stdint|stddef|stdbool)\.h[>"]',display,re.M)
assert not re.search(r'\btypedef\b',display)
print('PASS: UNOS pass29 native graphics + clean server-owned desktop contract')
print('  framebuffer: 376x160, 47-byte stride, 7,520 bytes')
print('  base desktop: menu + pattern only; movable windows are server-owned')
