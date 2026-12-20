#!/usr/bin/env python3
from pathlib import Path
import hashlib, re, sys
root=Path(__file__).resolve().parents[1]
app=(root/'RcProAm.c').read_text()
hdr=(root/'rcproam_spivram_mode.h').read_bytes()
core=(root/'rcproam_spivram_mode.c').read_bytes()
asm=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_bytes()
mk=(root/'default/Makefile').read_text()
carh=(root/'assets/car_sprites.h').read_text()
carc=(root/'assets/car_sprites.c').read_text()

def sha(b): return hashlib.sha256(b).hexdigest()
checks={
 'Pass169 mode C byte-identical': sha(core)=='66ce4a78eac2b31d16830875dfa58a4e3addf1dd5dde674d259ca068532e9be4',
 'Pass169 mode header byte-identical': sha(hdr)=='28bb3a5f3678204e5c78de554024e7109c36512bd3606a6b3324b925051ede9a',
 'Pass169 raster glue byte-identical': sha(asm)=='ff4ab266860440647bc555adc8129036ec95259bc8dd7657a6edc48de047ac4d',
 '36 RAM tiles retained':'#define RCPROAM_VM_RAM_TILES 36' in root.joinpath('rcproam_spivram_mode.h').read_text(),
 'four-car custom allocator':'#define TEST_CAR_COUNT 4u' in app and 'static void ProcessSpritesCustom' in app,
 'generic M18 processor absent from app':'M18ProcessSprites(' not in app,
 'fresh VSync retained':'static void WaitFreshVsync' in app and 'WaitFreshVsync();' in app,
 'packed 4bpp frame':'#define RCPROAM_CAR_PACKED_STRIDE 8u' in carh and '#define RCPROAM_CAR_FRAME_BYTES 128u' in carh,
 'four palettes':'#define RCPROAM_CAR_PALETTE_COUNT 4u' in carh and 'rcproam_car_palettes' in carc,
 'red green blue white explicit':all(x in app for x in ['RCPROAM_CAR_PALETTE_RED','RCPROAM_CAR_PALETTE_GREEN','RCPROAM_CAR_PALETTE_BLUE','RCPROAM_CAR_PALETTE_WHITE']),
 'Pass169 custom compositor palette expands':'rcproam_car_frame_pixels[0]' in app and 'pgm_read_byte(palette+index)' in app,
 'new palette assembly helper not present':'M18Blit4bppRun' not in app and 'M18Blit4bppRun' not in asm.decode(errors='ignore'),
 'car asset linked':'car_sprites.o' in mk and 'test_sprite.o' not in re.search(r'BASE_OBJECTS.*?\n\n',mk,re.S).group(0),
 'no storage/audio experiment in app':all(x not in app for x in ['M18AudioLoad','M18BootFs','M18AudioEnterLoadMode']),
}
failed=[]
for name,ok in checks.items():
    print(('PASS ' if ok else 'FAIL ')+name)
    if not ok: failed.append(name)
if failed: sys.exit(1)
print('PASS Pass202 is Pass169 video/allocation + packed four-palette car source only')
