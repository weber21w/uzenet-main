"""Compile the actual raft framebuffer code against an in-memory SPI RAM.

No renderer implementation is duplicated in this host adapter.
"""
import ctypes as C,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from party_wire import Raft
ROOT=Path(__file__).resolve().parents[1]

@contextmanager
def raft_renderer():
 with tempfile.TemporaryDirectory() as d:
  work=Path(d);(work/'avr').mkdir();(work/'avr/pgmspace.h').write_text('#include <stdint.h>\n#define PROGMEM\n#define pgm_read_byte(p) (*(const uint8_t*)(p))\n#define pgm_read_word(p) (*(const uint16_t*)(p))\n')
  (work/'spiram.h').write_text('#include <stdint.h>\nvoid SpiRamReadInto(uint8_t,uint16_t,void*,uint16_t);\nvoid SpiRamWriteFrom(uint8_t,uint16_t,const void*,uint16_t);\nvoid SpiRamWriteU8(uint8_t,uint16_t,uint8_t);\n')
  (work/'stub.c').write_text('''#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "raft_render.h"
static uint8_t memory[65536];
void SpiRamReadInto(uint8_t b,uint16_t a,void *p,uint16_t n){assert(!b && (uint32_t)a+n<=65536);memcpy(p,memory+a,n);}
void SpiRamWriteFrom(uint8_t b,uint16_t a,const void *p,uint16_t n){assert(!b && (uint32_t)a+n<=65536);memcpy(memory+a,p,n);}
void SpiRamWriteU8(uint8_t b,uint16_t a,uint8_t v){assert(!b);memory[a]=v;}
void TestAssets(const uint8_t *data,uint16_t n){memcpy(memory+0x4000,data,n);OregonRaftRenderBegin();}
void TestRender(const OregonRaftState *r,uint8_t *out){OregonRaftDrawFrame(r);memcpy(out,memory,7680);}
void TestSaveRestore(uint8_t *out){OregonRaftSaveScene();memset(memory,0xa5,7680);OregonRaftRestoreScene();memcpy(out,memory,7680);}
void TestGlide(int8_t position,uint8_t *out){OregonRaftDrawGlide(position);memcpy(out,memory,7680);}
static uint8_t saved_memory[65536];static Actor saved_actors[3];static uint16_t saved_tick;
void TestCheckpointSave(void){memcpy(saved_memory,memory,sizeof(memory));memcpy(saved_actors,actors,sizeof(actors));saved_tick=rendered_tick;}
void TestCheckpointLoad(uint8_t *out){memcpy(memory,saved_memory,sizeof(memory));memcpy(actors,saved_actors,sizeof(actors));rendered_tick=saved_tick;memcpy(out,memory,7680);}

''')
  (work/'combined.c').write_text('#include "'+str(ROOT/'raft_render.c')+'"\n#include "stub.c"\n')
  so=work/'render.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(work),'-I',str(ROOT),str(work/'combined.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.TestAssets.argtypes=[C.POINTER(C.c_uint8),C.c_uint16];lib.TestRender.argtypes=[C.POINTER(Raft),C.POINTER(C.c_uint8)]
  lib.TestCheckpointLoad.argtypes=[C.POINTER(C.c_uint8)]
  lib.TestGlide.argtypes=[C.c_int8,C.POINTER(C.c_uint8)]
  lib.TestSaveRestore.argtypes=[C.POINTER(C.c_uint8)]
  yield lib
