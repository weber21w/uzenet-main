#!/usr/bin/env python3
"""Validate pass292's Mode-1 BASE/title and direct-setup/reset handoff."""
from pathlib import Path
import re
from PIL import Image

R=Path(__file__).resolve().parents[1]

def need(c,m):
    if not c: raise SystemExit('FAIL: '+m)

def read(p): return (R/p).read_text()

intro=read('intro_main.c')
intromk=read('default/Makefile.intro')
mode1def=read('kernel/videoMode1/videoMode1.def.h')
mode1asm=read('kernel/videoMode1/videoMode1.s')
engine=read('engine.h')
gui=read('gui.h')
boot=read('bootfs.c')
booth=read('bootfs.h')
inputh=read('input.h')
main=read('main.c')
preview=read('previewstream.c')
previewh=read('previewstream.h')
titleinc=read('data/title_mode1.inc')
generator=read('tools/build_title_mode1.py')

# BASE is now a true Mode-1-only 240x176/8x8 ROM.
need('-DVIDEO_MODE=1' in intromk and '-DTILE_WIDTH=8' in intromk,'BASE is not built as 8x8 Mode 1')
need('-DSCREEN_TILES_V=22' in intromk and '-DVRAM_TILES_V=22' in intromk,'BASE is not 30x22 / 176 lines')
need('VMODE_FUNC sub_video_mode1' in mode1def and '#define VRAM_TILES_H 30' in mode1def,'custom Mode 1 definition missing')
need('WAIT r19,1334' in mode1asm and 'lds r16,render_lines_count' in mode1asm and 'ldi r18,SCREEN_TILES_H' in mode1asm and 'mode1_loop:' in mode1asm,'Mode 1 runtime raster/timing compensation missing')
need('SPRITES_ENABLED 0' in mode1def,'BASE Mode 1 unexpectedly enables sprites')
need('u8 ram_tiles[512];' in intro,'BASE no longer has the 512-byte SD sector staging buffer')

# Deterministic user-authored title: full screen, >256 tiles and exact 2x2 cursor move.
img=Image.open(R/'data/graphics/title.png').convert('RGB')
need(img.size==(240,176),'title source is not exactly 240x176')
for rgb in set(img.getdata()):
    r,g,b=rgb
    rv=round(r*7/255); gv=round(g*7/255); bv=round(b*3/255)
    need(rgb==(round(rv*255/7),round(gv*255/7),round(bv*255/3)),f'non-BBGGGRRR title color {rgb}')
need('#define TITLE_MODE1_TILE_COUNT 351U' in titleinc,'title dedupe is no longer the expected 351 tiles')
need('const u16 TitleMode1Map[30U*22U]' in titleinc,'title map is not 30x22 16-bit indices')
need('#define TITLE_CURSOR_X 9U' in titleinc and '#define TITLE_CURSOR_LOCAL_Y 16U' in titleinc and '#define TITLE_CURSOR_UZENET_Y 18U' in titleinc,'authored cursor positions changed')
need('const u16 TitleMode1Cursor[4]' in titleinc,'2x2 authored cursor tile set missing')
need("title must be 240x176" in generator and "UZENET cursor destination" in generator,'title generator does not validate geometry/cursor destination')
need('SetTileTable((const char *)TitleMode1Tiles)' in intro and 'pgm_read_word(&TitleMode1Map' in intro,'BASE does not draw the generated Mode-1 title')
need('TitleCursor(choice)' in intro and 'choice^=1U' in intro,'LOCAL/UZENET cursor selection missing')

# LOCAL/UZENET both leave BASE once and land in MAP0 setup. UzeNet connection
# stays in MAP0 to preserve the already proven Mode-3/UART runtime path.
need('MB_RESUME_TARGET_SETUP' in intro and 'MB_RESUME_NET_CONNECT' in intro,'BASE title does not request setup/UzeNet handoff')
need('if(BootFsBootBundle(0)) return' in intro,'BASE does not chainload ADPCM MAP0 after selection')
need('if(resume==MB_RESUME_SETUP)' in engine and 'UzeNetConnect(local_count)' in engine,'MAP0 direct setup/UzeNet bootstrap missing')
need('guistate=GSETUPMENU' in engine and 'StartSong(SETUP_SONG_OFFSET)' in engine,'MAP0 setup entry is incomplete')
need('#if !defined(MEGABOMBER_BASE_PARENT)' in gui and 'void MainMenu()' in gui,'legacy MAP0 title is not excluded from dedicated-BASE releases')
need('#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)' in preview and 'TitlePrepareRam' in preview,'legacy Mode-3 title helper is not excluded from dedicated-BASE MAP0')
need('#if MAP == 0 && !defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_ADPCM)' in previewh,'legacy title helper declarations are not excluded from dedicated-BASE MAP0')

# Record-zero BASE chainload and warm-cache return avoid a 3.55 MB reload.
need('u8 BootFsBootBase(void)' in boot and 'return BootFsBootRecord(0U);' in boot,'record-zero BASE chainload helper missing')
need('u8 BootFsBootBase(void);' in booth,'BASE chainload API declaration missing')
need('IntroAdoptWarmCache' in intro and 'if(r!=MB_RESUME_FRONTEND) return 0' in intro,'warm BASE cache-adoption path missing')
need('BootFsAdoptResumeCache(INTRO_CACHE_ALL)' in intro,'warm BASE return does not adopt the trusted resident cache')
need('if(!warm)' in intro and 'BootFsIntroLoadBegin()' in intro and 'BootFsIntroLoadStep()' in intro,'cold/warm incremental loading split missing')

# Kernel reset chord was intentionally removed years ago; gameplay now catches
# the same raw SNES chord and chainloads BASE, with watchdog fallback.
need('(p1&(BTN_B|BTN_Y|BTN_SELECT|BTN_START))' in inputh and 'MbSoftResetToBase();' in inputh,'custom reset chord detection missing')
need('void MbSoftResetToBase(void)' in main and 'BootFsBootBase()' in main,'custom reset does not chainload BASE')
need('wdt_enable(WDTO_15MS)' in main,'custom reset lacks bootloader/watchdog fallback')
need('MB_RESUME_TARGET_FRONTEND|MAP' in main,'custom reset does not preserve warm frontend/cache handoff')

# Setup reload now means record-zero BASE for ADPCM MAP0 as well as children.
need('RELOAD BASE ROM?' in gui and 'if(BootFsBootBase()) return' in gui,'setup reload does not target BASE')
need('#ifdef MEGABOMBER_BASE_PARENT' in gui,'gameplay MAP0 cannot use RELOAD BASE ROM')

print('PASS: shared BASE is Mode 1, 30x22 8x8 tiles / 240x176, with 351-tile authored title')
print('PASS: 2x2 white bomber cursor moves exactly two tile rows between LOCAL and UZENET')
print('PASS: title selection chainloads MAP0 directly into setup in both editions; gameplay MAP0 carries no title')
print('PASS: warm BASE returns preserve resident caches; gameplay reset chord chainloads BASE with watchdog fallback')
