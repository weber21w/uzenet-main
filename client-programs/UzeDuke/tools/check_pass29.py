#!/usr/bin/env python3
"""Pass 29 checks: E1L1 silent transporter, sky seams and solo test build."""
from __future__ import annotations
import argparse, importlib.util, re, shutil, subprocess, sys, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
HEADER=ROOT/'maps'/'build_map_e1l1.h'
SOURCE=ROOT/'UzeDuke.c'
MAKEFILE=ROOT/'default'/'Makefile'
GEN=ROOT/'tools'/'gen_build_map.py'

def must(text:str,needle:str,where:str)->None:
    if needle not in text: raise SystemExit(f'pass29: missing {needle!r} in {where}')

def macro_int(text:str,name:str)->int:
    m=re.search(rf'^#define\s+{re.escape(name)}\s+(\d+)u?\s*$',text,re.M)
    if not m: raise SystemExit(f'pass29: missing integer macro {name}')
    return int(m.group(1))

def load_generator():
    spec=importlib.util.spec_from_file_location('uzeduke_gen_build_map',GEN)
    mod=importlib.util.module_from_spec(spec); assert spec.loader; spec.loader.exec_module(mod)
    return mod

def host_compile()->None:
    gcc=shutil.which('gcc')
    if not gcc:
        print('pass29: host gcc unavailable; syntax checks skipped'); return
    with tempfile.TemporaryDirectory(prefix='uzeduke-pass29-') as td:
        st=Path(td); (st/'avr').mkdir()
        (st/'avr'/'pgmspace.h').write_text("""#ifndef AVR_PGMSPACE_H
#define AVR_PGMSPACE_H
#include <stdint.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif
""")
        (st/'avr'/'io.h').write_text("""#ifndef AVR_IO_H
#define AVR_IO_H
#include <stdint.h>
#define _BV(x) (1u<<(x))
#endif
""")
        (st/'uzebox.h').write_text("""#ifndef UZEBOX_H
#define UZEBOX_H
#include <stdint.h>
#define BTN_UP 0x0001u
#define BTN_DOWN 0x0002u
#define BTN_LEFT 0x0004u
#define BTN_RIGHT 0x0008u
#define BTN_START 0x0010u
#define BTN_SELECT 0x0020u
#define BTN_SL 0x0040u
#define BTN_SR 0x0080u
#define BTN_Y 0x0100u
#define BTN_B 0x0200u
#define BTN_A 0x0400u
#define BTN_X 0x0800u
#define BTN_L 0x1000u
#define BTN_R 0x2000u
#define PATCH_END 0
#define PC_WAVE 1
#define PC_ENV_SPEED 2
#define PC_ENV_VOL 3
#define PC_PITCH 4
#define PC_NOTE_CUT 5
struct PatchStruct { uint8_t type; const void *pcmData; const char *cmdStream; uint8_t loopStart; uint8_t loopEnd; };
static inline void InitMusicPlayer(const struct PatchStruct *p){(void)p;}
static inline void SetMasterVolume(uint8_t v){(void)v;}
static inline void TriggerFx(uint8_t i,uint8_t v,uint8_t r){(void)i;(void)v;(void)r;}
static inline uint16_t ReadJoypad(uint8_t p){(void)p;return 0;}
static inline void WaitVsync(uint8_t n){(void)n;}
static inline uint16_t GetPrngNumber(uint16_t a){(void)a;return 1;}
static inline void SetUserPostVsyncCallback(void (*f)(void)){(void)f;}
static inline void SetUserPreVsyncCallback(void (*f)(void)){(void)f;}
static inline uint16_t GetVsyncCounter(void){return 0;}
static inline uint16_t GetTrueRandomSeed(void){return 1;}
extern uint8_t *sBuffer;
#endif
""")
        base=[gcc,'-fsyntax-only','-std=gnu99','-Os','-Wall','-Wextra','-Werror',
              '-I',str(st),'-I',str(ROOT),'-DVIDEO_MODE=23','-DVM23_POINTER_FLIP=1','-DVM23_BUFFER_SIZE=1024',
              '-DWITH_KEYBOARD=0','-DWITH_LINK_CHAT=0','-DDOOM_ENABLE_SFX=1','-DDOOM_FRAME_TICKS=2',
              '-DDOOM_BLINK_CROSSHAIR=1','-DDOOM_ENEMY_FLICKER=1','-DDOOM_SURFACE_STIPPLE=0',
              '-DDOOM_ENABLE_TELEPORTS=0']
        for bots in (0,1):
            common=base+[f'-DDOOM_ENABLE_BOTS={bots}']
            for map_id in (1,2,3,4,5,7,8):
                subprocess.run(common+[f'-DDOOM_MAP={map_id}',str(SOURCE)],check=True,
                               stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        subprocess.run(base+['-DDOOM_ENABLE_BOTS=0','-DDOOM_MAP=8',str(ROOT/'UzeDukeSounds.c')],check=True,
                       stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    print('pass29: strict host syntax passed with BOTS=0 and BOTS=1 across Duke + six Doom targets')

def main()->None:
    ap=argparse.ArgumentParser()
    ap.add_argument('--grp',type=Path,help='Legally owned DUKE3D.GRP for deterministic regeneration checks')
    args=ap.parse_args()
    mf=MAKEFILE.read_text(); src=SOURCE.read_text(); hdr=HEADER.read_text()
    must(mf,'PROJECT = UzeDuke','Makefile'); must(mf,'MAP ?= E1L1','Makefile')
    must(mf,'BOTS ?= 0','Makefile'); must(mf,'-DDOOM_ENABLE_BOTS=$(BOTS)','Makefile')
    must(src,'static void doom_bot_reset(void) {}','UzeDuke.c')
    must(src,'build_check_transport(','UzeDuke.c'); must(src,'BUILD_SEG_FRONT_SKY','UzeDuke.c')
    must(src,'Two parallax ceilings share an unbounded sky opening','UzeDuke.c')

    sectors=macro_int(hdr,'BUILD_SECTOR_COUNT'); walls=macro_int(hdr,'BUILD_WALL_COUNT')
    overflow=macro_int(hdr,'BUILD_SECTOR_COUNT_OVERFLOW_COUNT'); starts=macro_int(hdr,'DOOM_DM_START_COUNT')
    transports=macro_int(hdr,'BUILD_TRANSPORT_COUNT')
    if (sectors,walls,overflow,starts,transports)!=(317,1937,3,7,2):
        raise SystemExit(f'pass29: unexpected E1L1 summary {(sectors,walls,overflow,starts,transports)}')
    must(hdr,'#define BUILD_WALL_SKY_CEILING 0x0800u','build_map_e1l1.h')
    must(hdr,'typedef struct __attribute__((packed)) { uint16_t sector; int16_t x,y; int8_t z; uint8_t pair; } BuildTransport;','build_map_e1l1.h')
    # Pass 31 reflects Build Y into UzeDuke's north-positive coordinate system.
    must(hdr,'{259u,575,-2599,35,1u}','build_map_e1l1.h'); must(hdr,'{272u,-1616,-923,18,0u}','build_map_e1l1.h')
    packed_bytes=walls*4+sectors*8+overflow*2+transports*8+starts*5+2*2+4
    if packed_bytes!=10349: raise SystemExit(f'pass29: size-accounting regression {packed_bytes}')

    if args.grp:
        g=load_generator(); raw=g.extract_grp(args.grp,'E1L1.MAP'); _start,ss,ww,sprites=g.parse_map(raw)
        se7=[sp for sp in sprites if sp[4]==g.SECTOREFFECTOR and sp[20]==g.SE_TRANSPORT]
        sky=[sid for sid,sec in enumerate(ss) if sec[4]&1]; sky_walls=sum(ss[sid][1] for sid in sky)
        if len(se7)!=2 or {sp[13] for sp in se7}!={259,272} or {sp[21] for sp in se7}!={252}:
            raise SystemExit('pass29: expected E1L1 SE7 259<->272 hitag252 pair not found')
        if len(sky)!=38 or sky_walls!=236:
            raise SystemExit(f'pass29: unexpected parallax sky summary {len(sky)} sectors/{sky_walls} walls')
        with tempfile.TemporaryDirectory(prefix='uzeduke-map29-') as td:
            out=Path(td)/'build_map_e1l1.h'
            cp=subprocess.run([sys.executable,str(GEN),'--grp',str(args.grp),'--map','E1L1.MAP','--display-name','E1L1','--output',str(out)],
                              check=True,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
            if out.read_bytes()!=HEADER.read_bytes(): raise SystemExit('pass29: checked-in E1L1 header differs from generator output')
            must(cp.stdout,'SE 7 static transporters: 2','generator output')
            must(cp.stdout,'parallax sky ceilings: 38','generator output')
            must(cp.stdout,'packed Build geometry/start estimate: 10349 bytes','generator output')
        print('pass29: source E1L1 SE7 259<->272/hitag252 and 38 parallax-sky ceiling sectors verified')

    host_compile()
    print('pass29: static E1L1 payload 10349 bytes; transporter adds 16 bytes and sky markers consume spare wall bit31')
    print('pass29: default solo test build compiles bot AI out; BOTS=1 restores it')

if __name__=='__main__': main()
