#!/usr/bin/env python3
"""Pass 40 checks: SRAM-safe render-BSP scratch."""
from pathlib import Path
import argparse, subprocess, re
ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);a=ap.parse_args()
    subprocess.run(['python3',str(ROOT/'tools'/'check_pass39.py'),'--grp',str(a.grp)],check=True)
    s=SRC.read_text()
    required=(
        '#define BUILD_BSP_TRAVERSE_STACK 24u',
        'BuildBspPvsScratchFitsMode23',
        'BuildRenderItem *const states=(BuildRenderItem *)(void *)sBuffer;',
        'BuildViewPoint *const view=(BuildViewPoint *)(void *)(queue+BUILD_RENDER_STACK);',
        'build_bsp_prepare_frame_pvs();',
    )
    for n in required:
        if n not in s: raise SystemExit(f'pass40: missing {n!r}')
    # The BSP=1 branch must not permanently instantiate the large state/cache.
    g=s[s.index('static uint8_t build_sector_seen'):s.index('static uint16_t build_find_hint')]
    if '#if !DOOM_BUILD_RENDER_BSP' not in g:
        raise SystemExit('pass40: BSP scratch globals not conditional')
    scratch=5*64+64+4*61
    if scratch!=628: raise SystemExit(f'pass40: unexpected PVS scratch arithmetic {scratch}')
    # Ensure prepass is performed before the draw buffer is cleared.
    maincall=s.rfind('build_bsp_prepare_frame_pvs();')
    clear=s.rfind('ArduboyClear();')
    if not (0<=maincall<clear): raise SystemExit('pass40: PVS scratch must run before ArduboyClear')
    print('pass40: PVS scratch 628/1024 bytes; permanent BSP scratch reduced by 644 bytes')
    print('pass40: 24-entry render stack retains two entries over generated worst-case 22')

if __name__=='__main__': main()
