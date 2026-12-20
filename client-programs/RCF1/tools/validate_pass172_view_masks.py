#!/usr/bin/env python3
from pathlib import Path
import subprocess, tempfile, textwrap
r=Path(__file__).resolve().parents[1]
h=(r/'rcproam_spivram_mode.h').read_text()
c=(r/'rcproam_spivram_mode.c').read_text()
d=(r/'RcProAm.c').read_text()
mk=(r/'default/Makefile').read_text()
defh=(r/'videoModeRcProAm/videoMode.def.h').read_text()
a=(r/'videoModeRcProAm/videoModeRcProAmSpiVram.s').read_text()
checks={
 'compile option defaults off': '#ifndef M18_SPRITE_VIEW_MASKS' in h and '#define M18_SPRITE_VIEW_MASKS 0' in h,
 'diagnostic enables option': 'M18_SPRITE_VIEW_MASKS ?= 0' in mk and '-DM18_SPRITE_VIEW_MASKS=$(M18_SPRITE_VIEW_MASKS)' in mk and 'M18_DISPLAY_LIST=1 M18_SPRITE_VIEW_MASKS=1 all' in mk,
 'assembly-facing defaults agree': '#define M18_SPRITE_VIEW_MASKS 0' in defh,
 'requires display list': '#error M18_SPRITE_VIEW_MASKS=1 requires M18_DISPLAY_LIST=1' in h,
 'view API': all(x in h for x in ['M18_DL_CMD_SET_VIEW','M18_VIEW_ALL','M18_VIEW_BIT(n)','uint8_t view_mask;']),
 'sprite descriptor view membership': 'Logical split-screen membership' in h,
 'independent display-list view state': 'section_view=M18_VIEW_ALL' in c and 'event->command==M18_DL_CMD_SET_VIEW' in c,
 'scanline-zero view state': 'dl->command==M18_DL_CMD_SET_VIEW' in c,
 'filter before sprite validation/allocation': c.index('if(!m18_sprite_visible_in_view(s,section_view)) continue;') < c.index('if(!m18_sprite_supported(s)){', c.index('#else /* M18_DISPLAY_LIST */')),
 'filter before compositing': 'if(!m18_sprite_visible_in_view(&sprites[i],section_view)) continue;' in c,
 'no raster assembly changes for view masks': 'M18_SPRITE_VIEW_MASKS' not in a,
 'demo initializes all-view sprites': 'TEST_SPRITE_VIEW_INIT , M18_VIEW_ALL' in d,
}
failed=False
for k,v in checks.items():
    print(('PASS' if v else 'FAIL'),k)
    failed |= not v
if failed: raise SystemExit(1)

base=['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2',
      '-DM18_DIRECT_ROW_STREAM=1','-DM18_KEEP_RAM_TILES_LIST=0',
      '-DM18_RAM_TILES=36','-DM18_MAX_SPRITES=16',
      '-DM18_MAX_SPRITE_WIDTH=64','-DM18_MAX_SPRITE_HEIGHT=64','-DM18_SPRITE_MASKS=1']
with tempfile.TemporaryDirectory() as td:
    td=Path(td)
    for vm in ('0','1'):
        out=td/f'm18_view_{vm}.o'
        subprocess.run(base+['-DM18_DISPLAY_LIST=1',f'-DM18_SPRITE_VIEW_MASKS={vm}',
                            '-DM18_MAX_SPLITS=4','-c',str(r/'rcproam_spivram_mode.c'),'-o',str(out)],check=True)
        print('PASS strict host compile M18_SPRITE_VIEW_MASKS='+vm)

    harness=td/'harness.c'
    harness.write_text(textwrap.dedent(r'''
        #include <stdint.h>
        #include <stdio.h>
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
            static uint8_t px[8*8];
            const uint8_t p1=M18_VIEW_BIT(0), p2=M18_VIEW_BIT(1);
            M18Sprite sprites[]={
                { 0,   8,8,8,8,0,px,0,p1 },
                { 16,104,8,8,8,0,px,0,p2 },
                { 32,  8,8,8,8,0,px,0,p2 },
                { 40, 92,8,8,8,0,px,0,M18_VIEW_ALL }
            };
            M18DisplayListEntry dl[]={
                { 0,  M18_DL_CMD_SET_VIEW,   0, 0, p1 },
                { 96, M18_DL_CMD_SET_CAMERA, 0,16, 0 },
                { 96, M18_DL_CMD_SET_VIEW,   0, 0, p2 },
                { M18_DL_END_SCANLINE,0,0,0,0 }
            };
            for(unsigned y=0;y<128;y++) for(unsigned x=0;x<128;x++) mem[y*128+x]=(uint8_t)(x+y);
            if(!RcProAmVmSetMap(0,128,128)) return 10;
            RcProAmVmSetFlashTilesBase(0);
            M18PrepareCamera(0,0);
            M18SetDisplayList(dl);
            if(!M18ProcessSprites(sprites,4)) return 11;
            if(rcproam_vm_ram_tile_used!=4u){
                fprintf(stderr,"expected 4 RAM tiles, got %u\n",rcproam_vm_ram_tile_used);
                return 12;
            }
            unsigned found=0;
            for(unsigned i=0;i<m18_raster_run_count;i++) if(m18_raster_run_starts[i]==96) found=1;
            if(!found) return 13;
            puts("PASS view masks: P1/P2 isolation + all-view split-crossing overlay");
            return 0;
        }
    '''))
    exe=td/'harness'
    subprocess.run(base+['-DM18_DISPLAY_LIST=1','-DM18_SPRITE_VIEW_MASKS=1','-DM18_MAX_SPLITS=4',
                         '-I',str(r),str(harness),str(r/'rcproam_spivram_mode.c'),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
