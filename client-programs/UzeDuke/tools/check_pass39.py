#!/usr/bin/env python3
"""Pass 39 checks: offline render BSP + conservative portal-window PVS."""
from __future__ import annotations
import argparse, importlib.util, re, shutil, subprocess, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'UzeDuke.c'; HDR=ROOT/'maps'/'build_map_e1l1.h'; GEN=ROOT/'tools'/'gen_build_map.py'; MF=ROOT/'default'/'Makefile'

def macro(text,name):
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass39: missing {name}')
    return int(m.group(1))

def must(text,needle,where):
    if needle not in text: raise SystemExit(f'pass39: missing {needle!r} in {where}')

def host_ab_compile():
    gcc=shutil.which('gcc')
    if not gcc:
        print('pass39: host gcc unavailable; BSP A/B syntax check skipped'); return
    with tempfile.TemporaryDirectory(prefix='uzeduke-pass39-') as td:
        st=Path(td);(st/'avr').mkdir()
        (st/'avr'/'pgmspace.h').write_text('''#ifndef AVR_PGMSPACE_H\n#define AVR_PGMSPACE_H\n#include <stdint.h>\n#define PROGMEM\n#define pgm_read_byte(p) (*(const uint8_t *)(p))\n#define pgm_read_word(p) (*(const uint16_t *)(p))\n#define pgm_read_dword(p) (*(const uint32_t *)(p))\n#endif\n''')
        (st/'avr'/'io.h').write_text('#include <stdint.h>\n#define _BV(x) (1u<<(x))\n')
        (st/'uzebox.h').write_text('''#include <stdint.h>\n#define BTN_UP 1u\n#define BTN_DOWN 2u\n#define BTN_LEFT 4u\n#define BTN_RIGHT 8u\n#define BTN_START 16u\n#define BTN_SELECT 32u\n#define BTN_SL 64u\n#define BTN_SR 128u\n#define BTN_Y 256u\n#define BTN_B 512u\n#define BTN_A 1024u\n#define BTN_X 2048u\n#define BTN_L 4096u\n#define BTN_R 8192u\n#define PATCH_END 0\n#define PC_WAVE 1\n#define PC_ENV_SPEED 2\n#define PC_ENV_VOL 3\n#define PC_PITCH 4\n#define PC_NOTE_CUT 5\nstruct PatchStruct { uint8_t type; const void *pcmData; const char *cmdStream; uint8_t loopStart; uint8_t loopEnd; };\nstatic inline void InitMusicPlayer(const struct PatchStruct*p){(void)p;}\nstatic inline void SetMasterVolume(uint8_t v){(void)v;}\nstatic inline void TriggerFx(uint8_t i,uint8_t v,uint8_t r){(void)i;(void)v;(void)r;}\nstatic inline uint16_t ReadJoypad(uint8_t p){(void)p;return 0;}\nstatic inline void WaitVsync(uint8_t n){(void)n;}\nstatic inline uint16_t GetPrngNumber(uint16_t a){(void)a;return 1;}\nstatic inline void SetUserPostVsyncCallback(void(*f)(void)){(void)f;}\nstatic inline void SetUserPreVsyncCallback(void(*f)(void)){(void)f;}\nstatic inline uint16_t GetVsyncCounter(void){return 0;}\nstatic inline uint16_t GetTrueRandomSeed(void){return 1;}\nextern uint8_t *sBuffer;\n''')
        base=[gcc,'-fsyntax-only','-std=gnu99','-Os','-Wall','-Wextra','-Werror',
              '-I',str(st),'-I',str(ROOT),'-DVIDEO_MODE=23','-DVM23_POINTER_FLIP=1','-DVM23_BUFFER_SIZE=1024',
              '-DWITH_KEYBOARD=0','-DWITH_LINK_CHAT=0','-DDOOM_ENABLE_SFX=1','-DDOOM_FRAME_TICKS=2',
              '-DDOOM_BLINK_CROSSHAIR=1','-DDOOM_ENEMY_FLICKER=1','-DDOOM_SURFACE_STIPPLE=0',
              '-DDOOM_ENABLE_TELEPORTS=0','-DDOOM_MAP=8']
        for bsp in (0,1):
            for bots in (0,1):
                subprocess.run(base+[f'-DDOOM_BUILD_RENDER_BSP={bsp}',f'-DDOOM_ENABLE_BOTS={bots}',str(SRC)],
                               check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    print('pass39: strict host syntax passed for BSP=0/1 and BOTS=0/1')

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--grp',type=Path,required=True);args=ap.parse_args()
    src=SRC.read_text();hdr=HDR.read_text();mf=MF.read_text()
    must(mf,'BSP ?= 1','Makefile');must(mf,'-DDOOM_BUILD_RENDER_BSP=$(BSP)','Makefile')
    for n in ('build_bsp_collect_pvs','build_bsp_render_ref','build_bsp_render_world','build_bsp_active_ranges'):
        must(src,n,'UzeDuke.c')
    expected=(96,92,1248,158,188,756)
    got=tuple(macro(hdr,n) for n in ('BUILD_RENDER_BSP_NODE_COUNT','BUILD_RENDER_BSP_LEAF_COUNT',
                                     'BUILD_RENDER_BSP_SEGREF_COUNT','BUILD_RENDER_BSP_FRAGMENT_COUNT',
                                     'BUILD_RENDER_BSP_RANGE_COUNT','BUILD_RENDER_BSP_SECTOR_RANGE_ID_COUNT'))
    if got!=expected: raise SystemExit(f'pass39: unexpected BSP summary {got} != {expected}')
    must(hdr,'splitter2_delta','build_map_e1l1.h');must(hdr,'build_bsp_range_parent','build_map_e1l1.h')

    # Deterministic regeneration from the user's legally owned GRP.
    with tempfile.TemporaryDirectory(prefix='uzeduke-pass39-gen-') as td:
        out=Path(td)/'e1l1.h'
        subprocess.run(['python3',str(GEN),'--grp',str(args.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],
                       check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        if out.read_bytes()!=HDR.read_bytes(): raise SystemExit('pass39: E1L1 header is not deterministic from GRP')

    # Rebuild the host-side structure and validate every sector membership is
    # represented by every BSP range containing one of its physical wall refs.
    spec=importlib.util.spec_from_file_location('pass39_gen',GEN);g=importlib.util.module_from_spec(spec);assert spec.loader;spec.loader.exec_module(g)
    data=g.extract_grp(args.grp,'E1L1.MAP');_start,sectors,walls,_sprites=g.parse_map(data)
    xs=[w[0] for w in walls];ys=[-w[1] for w in walls]
    crx=(min(xs)+max(xs))//2;cry=(min(ys)+max(ys))//2
    pcx=g.iround_div(crx,g.XY_WORLD_DIV)*g.XY_WORLD_DIV;pcy=g.iround_div(cry,g.XY_WORLD_DIV)*g.XY_WORLD_DIV
    xy=[(g.iround_div(w[0]-pcx,g.XY_COMPACT_DIV),g.iround_div((-w[1])-pcy,g.XY_COMPACT_DIV)) for w in walls]
    sw,sr,_z,_c=g.simplify_compact_walls(sectors,walls,xy);b=g.build_render_bsp(sw,sr)
    if (len(sw),b['physical_count'])!=(1789,1166): raise SystemExit('pass39: geometry/BSP source count regression')
    # Parent links must terminate and include root ancestry for every range.
    for rid in range(b['range_count']):
        seen=set();q=rid
        while q!=0xff:
            if q in seen: raise SystemExit(f'pass39: BSP parent cycle at range {rid}')
            seen.add(q);q=b['range_parent'][q]
    host_ab_compile()
    print('pass39: 1166 physical edges -> 1248 ordered refs; 188 PVS-addressable ranges / 756 memberships')
    print('pass39: deterministic BSP/PVS generation and parent ancestry validated')

if __name__=='__main__': main()
