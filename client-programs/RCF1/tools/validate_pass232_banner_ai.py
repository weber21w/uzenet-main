#!/usr/bin/env python3
"""Pass232: race-start banner band and human-paced AI steering."""
from pathlib import Path
import re, sys, shutil, subprocess
R=Path(__file__).resolve().parents[1]
fails=0
def ok(n,c):
    global fails
    print(('PASS ' if c else 'FAIL ')+n); fails+=0 if c else 1
rd=lambda p:(R/p).read_text()
g=rd('RcProAm.c'); vm=rd('rcproam_spivram_mode.c'); bh=rd('assets/banner_tiles.h'); th=rd('assets/track_assets.h')
ai=rd('rcp_ai.c'); mk=rd('default/Makefile'); inc=rd('assets/banner_tiles.inc')
n=int(re.search(r'RCP_BANNER_TILE_COUNT (\d+)u',bh).group(1)); first=int(re.search(r'RCP_BANNER_FIRST_TILE (\d+)u',bh).group(1))
ok('banner tiles follow the 195 track tiles and fit in 8-bit IDs', first==195 and first+n<=256)
ok('flash tile table sized for track + banner tiles', f'(RCPROAM_TRACK_TILE_COUNT+{n}u)' in th or (f'#define RCP_BANNER_FLASH_TILES {n}u' in th and '(RCPROAM_TRACK_TILE_COUNT+RCP_BANNER_FLASH_TILES)' in th))
ok('banner tile pixels: 64 bytes each', len(re.findall(r'0x[0-9a-f]{2}',inc))==n*64)
ids=[int(v) for v in re.findall(r'\b(\d{3})\b',bh.split('PROGMEM={',1)[1])]
ok('layouts use shared track or appended banner tile IDs', ids and all(0<=v<first+n for v in ids))
ok('band rows stream from their own SPI address (no raster change)', 'if(r<rcproam_vm_band_rows) a=(uint32_t)rcproam_vm_band_addr' in vm)
ok('band row heads come from the band map', 'RcpSpiRead((uint32_t)rcproam_vm_band_addr' in g)
ok('no sprite blits over the band unless enabled', '!rcproam_vm_band_sprites && (uint8_t)(top>>3)<rcproam_vm_band_rows' in g)
ok('countdown holds every car; AI drives only after GO', 'uint8_t in=0;' in g and 'if(go && inputs) in=inputs[i]&7u;' in g and 'if(go && (owned&(1u<<i)) && !(results.done&(1u<<i))) in=RcpAiDrive(' in g)
ok('banner slides off a tile per frame, then hands the camera back', 'rcproam_vm_band_addr++' in g and 'cam_lead_x=(int16_t)(((int16_t)(cam_lock_x' in g)
ok('banner object linked', 'rcp_banner.o' in mk)
ok('AI: one press per decision window', 'ai->press_n=(uint8_t)n' in ai and 'f>=ai->press_at && f<(uint8_t)(ai->press_at+ai->press_n)' in ai)
ok('AI: neutral gap and extra conviction before reversing', 'ai->idle<4u' in ai and 'RCP_AI_REVERSE_EXTRA' in ai)
if shutil.which('gcc'):
    sim=R/'tools/ai_sim'
    src=['../../car_physics.c','../../rcp_ai.c','../../assets/ai_line.c','../../assets/track_surface.c']
    b=subprocess.run(['gcc','-O2','-DRCP_HOST_TEST','-I../nes_equiv/shim','-I../..','-o','tune2','tune2.c']+src,cwd=sim,capture_output=True,text=True)
    ok('host tuning harness builds', b.returncode==0)
    if b.returncode==0:
        best={}; worst_rev=0; worst_lrs=0
        for d in (0,1,2):
            for p in (0,1,2):
                exe=sim/('tune2.exe' if sys.platform=='win32' else 'tune2')
                o=subprocess.run([str(exe),str(d),str(p)],cwd=sim,capture_output=True,text=True).stdout
                best.setdefault(d,[]).append(float(re.search(r'best ([\d.]+)s',o).group(1)))
                worst_rev=max(worst_rev,int(re.search(r'fast-reversals (\d+)',o).group(1)))
                worst_lrs=max(worst_lrs,float(re.search(r'L<->R/s ([\d.]+)',o).group(1)))
        avg={d:sum(v)/len(v) for d,v in best.items()}
        print('average best lap by difficulty:',{d:round(v,2) for d,v in avg.items()},'max L<->R/s',worst_lrs)
        ok('no left/right flicks (reversal without >=4 neutral frames)', worst_rev==0)
        ok('direction swaps stay human (<3 per second)', worst_lrs<3.0)
        ok('difficulty orders pace: Easy slower than Normal slower than Hard', avg[0]>avg[1]>avg[2])
        ok('Easy within ~15% of Hard (competitive)', avg[0]<avg[2]*1.15)
sys.exit(1 if fails else 0)
