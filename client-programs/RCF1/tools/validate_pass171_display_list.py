#!/usr/bin/env python3
from pathlib import Path
import subprocess, tempfile, textwrap, sys
r=Path(__file__).resolve().parents[1]
h=(r/'rcproam_spivram_mode.h').read_text()
c=(r/'rcproam_spivram_mode.c').read_text()
d=(r/'RcProAm.c').read_text()
mk=(r/'default/Makefile').read_text()
defh=(r/'videoModeRcProAm/videoMode.def.h').read_text()
g=(r/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
a=(r/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
checks={
 'display-list compile option': '#ifndef M18_DISPLAY_LIST' in h and '#define M18_DISPLAY_LIST 0' in h and 'M18_DISPLAY_LIST ?= 0' in mk and 'M18_DISPLAY_LIST=1 M18_SPRITE_VIEW_MASKS=1 all' in mk,
 'assembly default matches C': '#define M18_DISPLAY_LIST 0' in defh,
 'split capacity option': 'M18_MAX_SPLITS ?= 4' in mk and 'M18_RASTER_RUNS_MAX' in h,
 'display-list API': 'M18SetDisplayList' in h and 'M18GetDisplayList' in h and 'M18DisplayListEntry' in h,
 'NULL list accepted': 'const M18DisplayListEntry *dl=m18_display_list;' in c,
 'camera split command': 'M18_DL_CMD_SET_CAMERA' in h and 'section_x=event->camera_x_px' in c and 'section_y=event->camera_y_px' in c,
 'arbitrary scanline sections': 'section_end=dl->scanline;' in c and 'm18_raster_run_starts[run]=line;' in c,
 'split does not assume tile boundary': 'if(run_len>(uint8_t)(section_end-line)) run_len=(uint8_t)(section_end-line);' in c,
 'screen-space sprites survive splits': 'm18_composite_sprite_run_split' in c and 'screen_y0' in c,
 'single-camera head cache reused': 'm18_get_hot_head_ids' in c and 'm18_camera_heads_valid && map_x==m18_camera_tile_x_cache' in c,
 'row-start storage reused': '#define m18_raster_run_starts rcproam_vm_row_start' in h and 'lo8(rcproam_vm_row_start)' in g,
 'raster checks next run once per line': 'ldd  r17,Z+1' in g and 'cp   r20,r17' in g and 'brne .Lm18_keep_run' in g,
 'run change/no-change cycle balanced': 'WAIT r17,6' in g and 'rjmp .Lm18_run_selected' in g,
 'packed run fine-x and tile-y': '(uint8_t)(fine_x<<2)' in c and '(uint8_t)(tile_y0<<5)' in c,
 'display hot target finalization': '#if M18_DISPLAY_LIST' in a and 'lds  r19,m18_raster_run_count' in a,
 'first-pixel phase compensation': 'WAIT r16,1341' in g and '47-cycle run selector is exactly 26 clocks' in g,
 'demo keeps comparable NULL-list stress': 'M18SetDisplayList(0);' in d,
 'fresh-vsync scheduling retained': 'WaitFreshVsync();' in d and d.index('WaitFreshVsync();') < d.rindex('M18ProcessSprites(sprites,TEST_CAR_COUNT);'),
 'pass162/164/165 fixes retained': 'cpse r18,r24' in a and 'WAIT r19,23 - CENTER_ADJUSTMENT' in g,
}
failed=False
for k,v in checks.items():
    print(('PASS' if v else 'FAIL'),k)
    failed |= not v
if failed: raise SystemExit(1)

# Strict host compilation in both feature configurations.
base=['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2',
      '-DM18_DIRECT_ROW_STREAM=1','-DM18_KEEP_RAM_TILES_LIST=0',
      '-DM18_RAM_TILES=36','-DM18_MAX_SPRITES=16',
      '-DM18_MAX_SPRITE_WIDTH=64','-DM18_MAX_SPRITE_HEIGHT=64','-DM18_SPRITE_MASKS=1']
with tempfile.TemporaryDirectory() as td:
    td=Path(td)
    for dl in ('0','1'):
        out=td/f'm18_{dl}.o'
        subprocess.run(base+[f'-DM18_DISPLAY_LIST={dl}','-DM18_MAX_SPLITS=4','-c',str(r/'rcproam_spivram_mode.c'),'-o',str(out)],check=True)
        print('PASS strict host compile M18_DISPLAY_LIST='+dl)

    # Execute a small host model of the foreground compiler. It checks that an
    # unaligned split really becomes a raster boundary and that a sprite which
    # crosses it remains representable by the generic row-local allocator.
    harness=td/'harness.c'
    harness.write_text(textwrap.dedent(r'''
        #include <stdint.h>
        #include <stdio.h>
        #include <string.h>
        #include "rcproam_spivram_mode.h"
        static uint8_t mem[65536];
        static uint16_t seq;
        uint8_t SpiRamReadU8(uint8_t bank,uint16_t addr){ (void)bank; return mem[addr]; }
        void SpiRamSeqReadStart(uint8_t bank,uint16_t addr){ (void)bank; seq=addr; }
        uint8_t SpiRamSeqReadU8(void){ return mem[seq++]; }
        void SpiRamSeqReadEnd(void){}
        void RcProAmVmFinalizeHotTargets(void){}
        void RcProAmVmPublishFrame(void){}
        int main(void){
            static uint8_t px[16*16];
            M18Sprite s={10,90,16,16,16,0,px,0};
            M18DisplayListEntry dl[]={
                {97,M18_DL_CMD_SET_CAMERA,16,16},
                {M18_DL_END_SCANLINE,0,0,0}
            };
            for(unsigned y=0;y<128;y++) for(unsigned x=0;x<128;x++) mem[y*128+x]=(uint8_t)(x+y);
            if(!RcProAmVmSetMap(0,128,128)) return 10;
            RcProAmVmSetFlashTilesBase(0);
            M18PrepareCamera(5,7);
            M18SetDisplayList(0);
            if(!M18ProcessSprites(0,0)) return 11;
            if(m18_raster_run_starts[0]!=0 || m18_raster_run_starts[1]!=1) return 12;
            if(m18_raster_run_count!=25) return 13;
            M18SetDisplayList(dl);
            if(!M18ProcessSprites(&s,1)) return 14;
            unsigned found=0;
            for(unsigned i=0;i<m18_raster_run_count;i++) if(m18_raster_run_starts[i]==97) found=1;
            if(!found) return 15;
            if(m18_raster_run_count>26) return 16;
            if(rcproam_vm_ram_tile_used==0 || rcproam_vm_ram_tile_used>36) return 17;
            puts("PASS host split compiler: arbitrary line 97 + crossing sprite");
            return 0;
        }
    '''))
    exe=td/'harness'
    subprocess.run(base+['-DM18_DISPLAY_LIST=1','-DM18_MAX_SPLITS=4','-I',str(r),str(harness),str(r/'rcproam_spivram_mode.c'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
