from pathlib import Path
r=Path(__file__).resolve().parents[1]
h=(r/'rcproam_spivram_mode.h').read_text()
c=(r/'rcproam_spivram_mode.c').read_text()
d=(r/'RcProAm.c').read_text()
mk=(r/'default/Makefile').read_text()
a=(r/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
checks={
 'M18 public options': all(x in h for x in ['M18_RAM_TILES','M18_MAX_SPRITES','M18_MAX_SPRITE_WIDTH','M18_MAX_SPRITE_HEIGHT','M18_DIRECT_ROW_STREAM','M18_KEEP_RAM_TILES_LIST','M18_SPRITE_MASKS']),
 'generic runtime sprite descriptor': 'typedef struct {' in h and 'int16_t x;' in h and 'uint8_t width;' in h and 'const uint8_t *pixels;' in h and '} M18Sprite;' in h,
 'generic manual processor': 'uint8_t M18ProcessSprites(const M18Sprite *sprites,uint8_t count)' in c,
 'row-local direct lookup': 'uint8_t row_tile_index[RCPROAM_VM_SCAN_COLS]' in c and 'row_tile_index[col]=ri;' in c,
 '31-bit coverage mask': 'uint32_t touched=0;' in c and '1UL<<col' in c,
 'direct stream generation': 'stream[out++]=have_previous?' in c and 'M18_DIRECT_ROW_STREAM' in c,
 'optional old tile list': '#if M18_KEEP_RAM_TILES_LIST' in h and '#if M18_KEEP_RAM_TILES_LIST' in c,
 'coalesced map id run': 'm18_init_background_run' in c and 'SpiRamSeqReadStart' in c and 'SpiRamSeqReadU8' in c,
 'flash backgrounds': 'memcpy_P(dst,src,RCPROAM_VM_TILE_BYTES)' in c,
 'generic camera cache': 'void M18PrepareCamera' in c and 'm18_camera_heads_valid' in c,
 'demo uses M18 API': 'M18PrepareCamera(camera_x,camera_y);' in d and 'M18ProcessSprites(sprites,TEST_CAR_COUNT);' in d,
 'fresh vsync retained': 'static void WaitFreshVsync' in d and 'ClearVsyncFlag();' in d,
 'no old car lookup': 'find_ram_cell_in_row' not in d and 'ProcessSpritesCustom' not in d,
 'M18 make options': all(x in mk for x in ['M18_RAM_TILES ?=','M18_DIRECT_ROW_STREAM ?= 1','M18_KEEP_RAM_TILES_LIST ?= 0']),
 'pass165 zero-reg chain fix retained': 'cpse r18,r24' in a and 'cpse r18,r1' not in a,
}
failed=False
for k,v in checks.items():
 print(('PASS' if v else 'FAIL'),k)
 failed |= not v
raise SystemExit(1 if failed else 0)
