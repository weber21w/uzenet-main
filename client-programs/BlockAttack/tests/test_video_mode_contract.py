#!/usr/bin/env python3
from pathlib import Path
import re
import importlib.util

root = Path(__file__).resolve().parents[1]
defh = (root / "kernel_patch/blockattackMode20/videoMode.def.h").read_text()
asm = (root / "kernel_patch/blockattackMode20/videoMode20.s").read_text()
main = (root / "main.c").read_text()
makefile = (root / "default/Makefile").read_text()
tile_h = (root / "data/blockattack_tiles.h").read_text()

# Release/default build is the independent split-scroll custom raster.
assert re.search(r'^SPLIT_SCROLL\s*\?=\s*1\s*$', makefile, re.M)
assert '-DVIDEO_MODE=0 -DVIDEO_MODE_PATH=$(CUSTOM_VIDEO_MODE_PATH)' in makefile
assert '-DBA_STOCK_MODE3=0 -DBA_MODE3_CURSOR_SPRITES=0' in makefile

# Conservative stock Mode 3 fallback remains available with the historical RAM-tile cursor.
assert '-DVIDEO_MODE=3' in makefile
assert '-DSCROLLING=0' in makefile
assert '-DVRAM_TILES_H=30' in makefile
assert '-DVRAM_TILES_V=26' in makefile
assert '-DSCREEN_TILES_V=26' in makefile
assert '-DRAM_TILES_COUNT=$(CURSOR_RAM_TILES)' in makefile
assert '-DMAX_SPRITES=8' in makefile
assert 'CURSOR_RAM_TILES := 8' in makefile
assert '-DSPRITES_AUTO_PROCESS=1' in makefile
assert '-DSPRITES_VSYNC_PROCESS=1' in makefile
assert '-DBA_STOCK_MODE3=1' in makefile
assert '-DBA_MODE3_CURSOR_SPRITES=1' in makefile

required_defines = {
    "VMODE_FUNC": "sub_video_mode20",
    "TILE_WIDTH": "8",
    "TILE_HEIGHT": "8",
    "VRAM_TILES_H": "30",
    "VRAM_TILES_V": "26",
    "SCREEN_TILES_H": "30",
    "SCREEN_TILES_V": "26",
}
for name, value in required_defines.items():
    assert re.search(rf"#define\s+{name}\s+{re.escape(value)}\b", defh), (name, value)
assert ".global sub_video_mode20" in asm
assert '#define BLOCKATTACK_TILE_COUNT 218u' in tile_h

assert "SetTileTable((const char *)blockattack_tiles);" in main
assert "SetSpritesTileBank(0u, (const char *)blockattack_tiles);" in main
assert "ClearVram();" in main
assert ".DEFAULT_GOAL := all" in makefile
assert re.search(r"^all:\s+verify-video-mode", makefile, re.M)
assert "-DSOUND_MIXER=MIXER_TYPE_INLINE" in makefile
assert "-T $(KERNEL_DIR)/uzebox_linkscript.x" in makefile
assert "AVRSIZEFLAGS := -C --mcu=$(MCU)" in makefile

# The Uzebox DAC byte written to VIDEO_PORT is BBGGGRRR.
spec = importlib.util.spec_from_file_location("blockattack_generate_tiles", root / "tools/generate_tiles.py")
module = importlib.util.module_from_spec(spec)
assert spec.loader is not None
spec.loader.exec_module(module)
assert module.rgb332(255, 0, 0) == 0x07
assert module.rgb332(0, 255, 0) == 0x38
assert module.rgb332(0, 0, 255) == 0xC0
assert module.rgb332(255, 255, 255) == 0xFF
assert module.rgb332(*module.TRANSLUCENT_RGB) == 0xFE
print("video mode/build contract: smooth independent split-scroll default, stock Mode 3 fallback")
