"""Build isolated AVR checks against a local CUzeBox emulator core."""
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def symbols(path):
    raw = subprocess.check_output(['avr-nm', '-n', str(path)], text=True)
    return {name.split('.lto_priv.')[0]: int(addr, 16) - (0x800000 if int(addr, 16) >= 0x800000 else 0)
            for addr, name in re.findall(r'^([0-9a-fA-F]+)\s+\w\s+(\S+)$', raw, re.M)}


def build_host(emulator, out, source, *, debug=False):
    emulator = Path(emulator).resolve()
    out = Path(out).resolve()
    include = out / 'include/SDL2'
    include.mkdir(parents=True, exist_ok=True)
    (include / 'SDL.h').write_text('''#pragma once
#include <stdint.h>
typedef uint32_t Uint32; typedef uint16_t Uint16; typedef uint8_t Uint8;
typedef int32_t Sint32; typedef int32_t SDL_JoystickID;
static inline Uint32 SDL_GetMouseState(int*x,int*y){if(x)*x=0;if(y)*y=0;return 0;}
typedef union SDL_Event {Uint32 type;unsigned char pad[64];} SDL_Event;
#define SDL_QUIT 0x100u
static inline int SDL_PushEvent(SDL_Event*e){(void)e;return 1;}
''')
    prefix = (emulator / 'tests/serial_link/catacombs_pair_headless.c').read_text().split('static int hexbyte')[0]
    prefix = re.sub(r'/\* SPI is irrelevant.*?/\* Optional input devices', '/* Optional input devices', prefix, flags=re.S)
    if debug:
        prefix += '\nvoid cu_debug_timing_reset(void){}\n'
        if (emulator / 'debug_source.h').exists():
            # Profiling uses no interactive source stepping. Newer CUzeBox
            # cores reference these hooks even in a headless profiler build.
            prefix += '''
#include "debug_source.h"
int cu_debug_source_step_active=0;
int cu_debug_source_step_first=0;
void cu_debug_source_step_clear(void){}
void cu_debug_source_step_irq_enter(void){}
int cu_debug_source_step_tick(uint32_t next_pc,unsigned op){(void)next_pc;(void)op;return 0;}
'''
    path = out / 'harness.c'
    path.write_text(prefix + source)
    binary = out / 'harness'
    sources = ['cu_avr.c', 'cu_avrc.c', 'cu_avrfg.c', 'cu_ctr.c', 'cu_multitap.c', 'cu_vdev.c',
               'cu_uart.c', 'cu_spi.c', 'cu_spir.c', 'cu_spisd.c', 'cu_vfat.c', 'filesys.c']
    subprocess.run(['gcc', '-std=gnu17', '-O2', '-ffunction-sections', '-fdata-sections',
                    '-DHEADLESS=1', '-DFLAG_NOCONSOLE=1', '-DFLAG_SELFCONT=0', '-DENABLE_ESP=1',
                    *(['-DENABLE_DEBUGGER=1'] if debug else []),
                    '-I' + str(out / 'include'), '-I' + str(emulator), '-I' + str(out), str(path),
                    *[str(emulator / name) for name in sources], '-Wl,--gc-sections', '-o', str(binary)], check=True)
    return binary
