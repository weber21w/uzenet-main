#!/usr/bin/env python3
"""Build isolated native sources without changing the reference backend."""
from pathlib import Path
import hashlib
ROOT=Path(__file__).resolve().parents[2];out=ROOT/'native'
video=(ROOT/'video/video_4bpp.S').read_text()
a='RASTER_VAR g_row_status,128'
assert video.count(a)==1
video=video.replace(a,'.global native_band_pixels\nnative_band_pixels:\n'+a)
video=video.replace('RASTER_VAR g_row_aux,64','RASTER_VAR g_row_aux,64\n.skip 320 /* 16 complete 8x8 tiles, including the two unused repair buffers */')
video=video.replace('(.-.L_raster_start)>256','(.-.L_raster_start)>768')
a='ld r22,Z                       /* 18 clocks: row map + front flags */'
assert video.count(a)==1
video=video.replace(a,'clr r22\n    nop                            /* native canvas aliases the unused status bytes */')
(out/'NativeScanout.S').write_text('/* Generated from video/video_4bpp.S by tools/native/prepare.py. */\n'+video)
main=(ROOT/'QbertMain.c').read_text()
a=main.index('void QbertBackgroundWork(void) {');b=main.index('\nvoid QbertFramePresented',a)
main=main[:a]+'void QbertBackgroundWork(void){QbertUartPoll();}\n'+main[b:]
main=main.replace('int main(void) {\n    u8 screen=0,selection=0,mode=QBERT_GM_CLASSIC;',
    'static u8 screen=0,selection=0,mode=QBERT_GM_CLASSIC;\nvoid NativeReplayScene(void){\n    if(!screen)Menu(selection,mode);\n    else if(screen==3){QbertPlatformClear(0);QbertVideoTextFlash(30,48,PSTR("CONNECTING..."),10); }\n    else{QbertRedraw();QbertVideoStatus(PSTR(""),screen==2?qbert_net.local_mask:0);}\n}\nint main(void) {')
main=main.replace('#include "Qbert.h"','#include "../Qbert.h"').replace('#include "QbertVideo.h"','#include "../QbertVideo.h"').replace('#include "QbertCoproc.h"','#include "../QbertCoproc.h"').replace('#include "QbertClock.h"','#include "../QbertClock.h"').replace('#include "network/QbertNet.h"','#include "../network/QbertNet.h"')
main=main.replace('UZROMID1QBERTCP1','UZROMID1QBERTNT1')
main=main.replace('if(selection){\n                    QbertPlatformClear(0);','if(selection){\n                    screen=3;QbertPlatformClear(0);')
main=main.replace('/* A completed drawing list owns its snapshot. Advance local simulation\n * while that snapshot waits for SPI repair/blanking, with receive paused. */','/* Freeze the scene while the AVR renders all sixteen tile bands. */')
(out/'NativeMain.c').write_text(main)
net=(ROOT/'network/QbertNet.c').read_text().replace('#include "QbertNet.h"','#include "../network/QbertNet.h"').replace('#include "compat.h"','#include "native_compat.h"').replace("'C','P','1'","'N','T','1'")
(out/'NativeNet.c').write_text(net)
paths=[ROOT/p for p in ['Qbert.c','Qbert.h','Qbert.inc','QbertVideo.c','QbertHardware.c','QbertMain.c','network/QbertNet.c','video/video_4bpp.S','native/NativeRaster.c','native/NativeRaster.h','native/NativeBackend.c','native/Makefile','tools/native/prepare.py']]
h=hashlib.sha256()
for p in paths:h.update(p.read_bytes())
(out/'native_compat.h').write_text('#define QBERT_COMPAT_BYTES '+','.join(str(b) for b in h.digest()[:4])+'\n')
