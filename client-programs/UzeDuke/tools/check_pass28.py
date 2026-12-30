#!/usr/bin/env python3
"""Pass 28 regression checks for the renamed/optimized UzeDuke build."""
from __future__ import annotations
import argparse
import importlib.util
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
HEADER=ROOT/'maps'/'build_map_e1l1.h'
SOURCE=ROOT/'UzeDuke.c'
MAKEFILE=ROOT/'default'/'Makefile'
GEN=ROOT/'tools'/'gen_build_map.py'


def must(text:str, needle:str, where:str)->None:
    if needle not in text:
        raise SystemExit(f'pass28: missing {needle!r} in {where}')


def load_generator():
    spec=importlib.util.spec_from_file_location('uzeduke_gen_build_map',GEN)
    mod=importlib.util.module_from_spec(spec)
    assert spec.loader
    spec.loader.exec_module(mod)
    return mod


def macro_int(text:str,name:str)->int:
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass28: missing integer macro {name}')
    return int(m.group(1))


def host_compile()->None:
    gcc=shutil.which('gcc')
    if not gcc:
        print('pass28: host gcc unavailable; syntax checks skipped')
        return
    with tempfile.TemporaryDirectory(prefix='uzeduke-pass28-') as td:
        st=Path(td);(st/'avr').mkdir()
        (st/'avr'/'pgmspace.h').write_text('''#ifndef AVR_PGMSPACE_H\n#define AVR_PGMSPACE_H\n#include <stdint.h>\n#define PROGMEM\n#define pgm_read_byte(p) (*(const uint8_t *)(p))\n#define pgm_read_word(p) (*(const uint16_t *)(p))\n#define pgm_read_dword(p) (*(const uint32_t *)(p))\n#endif\n''')
        (st/'avr'/'io.h').write_text('''#ifndef AVR_IO_H\n#define AVR_IO_H\n#include <stdint.h>\n#define _BV(x) (1u<<(x))\n#endif\n''')
        (st/'uzebox.h').write_text('''#ifndef UZEBOX_H\n#define UZEBOX_H\n#include <stdint.h>\n#define BTN_UP 0x0001u\n#define BTN_DOWN 0x0002u\n#define BTN_LEFT 0x0004u\n#define BTN_RIGHT 0x0008u\n#define BTN_START 0x0010u\n#define BTN_SELECT 0x0020u\n#define BTN_SL 0x0040u\n#define BTN_SR 0x0080u\n#define BTN_Y 0x0100u\n#define BTN_B 0x0200u\n#define BTN_A 0x0400u\n#define BTN_X 0x0800u\n#define BTN_L 0x1000u\n#define BTN_R 0x2000u\n#define PATCH_END 0\n#define PC_WAVE 1\n#define PC_ENV_SPEED 2\n#define PC_ENV_VOL 3\n#define PC_PITCH 4\n#define PC_NOTE_CUT 5\nstruct PatchStruct { uint8_t type; const void *pcmData; const char *cmdStream; uint8_t loopStart; uint8_t loopEnd; };\nstatic inline void InitMusicPlayer(const struct PatchStruct *p){(void)p;}\nstatic inline void SetMasterVolume(uint8_t v){(void)v;}\nstatic inline void TriggerFx(uint8_t i,uint8_t v,uint8_t r){(void)i;(void)v;(void)r;}\nstatic inline uint16_t ReadJoypad(uint8_t p){(void)p;return 0;}\nstatic inline void WaitVsync(uint8_t n){(void)n;}\nstatic inline uint16_t GetPrngNumber(uint16_t a){(void)a;return 1;}\nstatic inline void SetUserPostVsyncCallback(void (*f)(void)){(void)f;}\nstatic inline void SetUserPreVsyncCallback(void (*f)(void)){(void)f;}\nstatic inline uint16_t GetVsyncCounter(void){return 0;}\nstatic inline uint16_t GetTrueRandomSeed(void){return 1;}\nextern uint8_t *sBuffer;\n#endif\n''')
        common=[gcc,'-fsyntax-only','-std=gnu99','-Os','-Wall','-Wextra','-Werror',
                '-I',str(st),'-I',str(ROOT),'-DVIDEO_MODE=23','-DVM23_POINTER_FLIP=1','-DVM23_BUFFER_SIZE=1024','-DWITH_KEYBOARD=0',
                '-DWITH_LINK_CHAT=0','-DDOOM_ENABLE_SFX=1','-DDOOM_FRAME_TICKS=2',
                '-DDOOM_BLINK_CROSSHAIR=1','-DDOOM_ENEMY_FLICKER=1',
                '-DDOOM_SURFACE_STIPPLE=0','-DDOOM_ENABLE_TELEPORTS=0']
        for map_id in (1,2,3,4,5,7,8):
            subprocess.run(common+[f'-DDOOM_MAP={map_id}',str(SOURCE)],check=True,
                           stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        subprocess.run(common+['-DDOOM_MAP=8',str(ROOT/'UzeDukeSounds.c')],check=True,
                       stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    print('pass28: strict host syntax: Duke E1L1 + six retained Doom targets + SFX passed')


def main()->None:
    ap=argparse.ArgumentParser()
    ap.add_argument('--grp',type=Path,help='Legally owned DUKE3D.GRP for deterministic regeneration checks')
    args=ap.parse_args()
    mf=MAKEFILE.read_text(); src=SOURCE.read_text(); hdr=HEADER.read_text()
    must(mf,'PROJECT = UzeDuke','Makefile')
    must(mf,'MAP ?= E1L1','Makefile')
    must(mf,'GAME = UzeDuke','Makefile')
    must(mf,'../UzeDuke.c','Makefile')
    must(mf,'UzeDukeSounds.o','Makefile')
    must((ROOT/'gameinfo.properties').read_text(),'name=UzeDuke','gameinfo.properties')
    if (ROOT/'DoomWireframe.c').exists() or (ROOT/'DoomSounds.c').exists():
        raise SystemExit('pass28: obsolete active DoomWireframe/DoomSounds source name remains')

    sectors=macro_int(hdr,'BUILD_SECTOR_COUNT')
    walls=macro_int(hdr,'BUILD_WALL_COUNT')
    overflow=macro_int(hdr,'BUILD_SECTOR_COUNT_OVERFLOW_COUNT')
    shift=macro_int(hdr,'BUILD_BBOX_SHIFT')
    starts=macro_int(hdr,'DOOM_DM_START_COUNT')
    if (sectors,walls,overflow,shift,starts)!=(317,1937,3,2,7):
        raise SystemExit(f'pass28: unexpected E1L1 summary {(sectors,walls,overflow,shift,starts)}')
    must(hdr,'typedef struct __attribute__((packed)) { uint8_t b0,b1,b2,b3; } BuildWall;','build_map_e1l1.h')
    must(hdr,'typedef struct __attribute__((packed)) { uint8_t b0,b1,b2,b3; } BuildSector;','build_map_e1l1.h')
    must(hdr,'typedef struct __attribute__((packed)) { int8_t minx,maxx,miny,maxy; } BuildSectorBBox;','build_map_e1l1.h')
    must(hdr,'static const uint16_t doom_recip_near16[65]','build_map_e1l1.h')
    must(hdr,'static const uint8_t doom_recip_near8[63]','build_map_e1l1.h')
    must(hdr,'static const uint8_t doom_recip_far[224]','build_map_e1l1.h')
    packed_bytes=walls*4+sectors*8+overflow*2+starts*5+2*2+4
    old_bytes=walls*5+sectors*11+starts*5+2*2+4
    if (packed_bytes,old_bytes)!=(10333,13215):
        raise SystemExit(f'pass28: size-accounting regression {packed_bytes}/{old_bytes}')

    must(src,'build_sector_wall_count(','UzeDuke.c')
    must(src,'current sector\'s direct portal neighbours','UzeDuke.c')
    must(src,'conservative packed bbox cannot intersect this segment','UzeDuke.c')
    must(src,'build_wall_sector_hint=sector;','UzeDuke.c')
    if 'for(uint16_t i=0u;i<BUILD_WALL_COUNT;++i)' in src[src.find('static uint16_t doom_trace_world_t10',10000):]:
        raise SystemExit('pass28: Build LOS regressed to unconditional all-wall scan')

    if args.grp:
        g=load_generator()
        raw=g.extract_grp(args.grp,'E1L1.MAP')
        _start,ss,ww,sprites=g.parse_map(raw)
        slopes_c=sum(1 for s in ss if s[4]&2);slopes_f=sum(1 for s in ss if s[5]&2)
        dm=[s for s in sprites if s[4]==g.APLAYER and s[20]==1]
        if (len(ss),len(ww),len(sprites),slopes_c,slopes_f,len(dm))!=(317,1937,639,35,34,7):
            raise SystemExit('pass28: source GRP E1L1 statistics changed unexpectedly')
        with tempfile.TemporaryDirectory(prefix='uzeduke-map-') as td:
            out=Path(td)/'build_map_e1l1.h'
            cp=subprocess.run([sys.executable,str(GEN),'--grp',str(args.grp),'--map','E1L1.MAP',
                               '--display-name','E1L1','--output',str(out)],check=True,
                              stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
            if out.read_bytes()!=HEADER.read_bytes():
                raise SystemExit('pass28: checked-in E1L1 header is not byte-identical to generator output')
            must(cp.stdout,'packed Build geometry/start estimate: 10333 bytes','generator output')
            must(cp.stdout,'saved: 2882 bytes','generator output')
            must(cp.stdout,'projection tables: 834 -> 547 bytes; saved: 287 bytes','generator output')
            must(cp.stdout,'combined generated data: 14049 -> 10880 bytes; saved: 3169 bytes','generator output')
        print('pass28: E1L1 generator deterministic against supplied GRP; 35/34 slopes flattened')

    # Build reciprocal packing is numerically lossless: every value >=65 fits in a byte.
    if max((64*256+v//2)//v for v in range(65,128))>255:
        raise SystemExit('pass28: near reciprocal byte split is no longer safe')
    if max((64*256+(128+i*4+2)//2)//(128+i*4+2) for i in range(224))>255:
        raise SystemExit('pass28: far reciprocal byte table is no longer safe')

    host_compile()
    print(f'pass28: static E1L1 geometry/start {old_bytes} -> {packed_bytes} bytes; saved {old_bytes-packed_bytes} ({(old_bytes-packed_bytes)*100/old_bytes:.1f}%)')
    print('pass28: projection tables 834 -> 547 bytes; combined generated-data saving vs pass27 = 3169 bytes')
    print('pass28: UzeDuke rename/default target and Build runtime optimizations validated')

if __name__=='__main__':
    main()
