#!/usr/bin/env python3
"""Run production background/hunter blits against original initial HGR images."""
import ctypes as C,hashlib,json,re,subprocess,tempfile
from pathlib import Path
from verify_hunt_field import Field
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=(ROOT/'hunting_game.c').read_text()
 def part(a,b):return source[source.index(a):source.index(b)]
 tables='\n'.join(re.search(r'static const uint8_t '+n+r'[^;]+;',source).group(0) for n in ('hunt_orig_hunter_base','hunt_orig_hunter_flip','hunt_orig_walk_frame_offset'))
 wrapper='''#include <stdint.h>
#include <string.h>
#include "hunt_field.h"
#include "hunt_random.h"
#include "data/generated/sd/runtime_cache.inc"
#include "data/generated/runtime/runtime_blob.inc"
#define PROGMEM
#define WaitHsyncSafe(n) ((void)(n))
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define A2HGR_HEIGHT 192u
#define A2HGR_BYTES_PER_ROW 40u
#define HUNT_W 280
#define HUNT_H 192
#define HUNT_BG_BANK 0u
#define HUNT_BG_ADDR 0x2000u
static uint8_t rowbuf[12],spritebuf[84],ram[65536];
static const uint8_t *blob;
static void OregonCacheRead(uint16_t offset,void *out,uint16_t size){memcpy(out,blob+(uint16_t)(offset-OTCACHE_UZEBLOB_OFFSET),size);}
static uint8_t A2HgrFramebufferBank(void){return 0;}
static uint16_t A2HgrFramebufferAddress(void){return 0;}
static void SpiRamWriteFrom(uint8_t bank,uint16_t address,const void *data,uint16_t size){(void)bank;memcpy(ram+address,data,size);}
static void SpiRamReadInto(uint8_t bank,uint16_t address,void *out,uint16_t size){(void)bank;memcpy(out,ram+address,size);}
'''+tables+part('static uint8_t hunt_live_updates','static uint16_t hunt_fields')+part('static void hunt_load_background','static void restore_rect')+part('static void draw_hgr_sprite','static uint8_t eligible_species')+part('static void draw_hunter','static uint8_t hunter_blocked')+'''
void load_background(const uint8_t *input,OregonHuntField *field,uint8_t *out){
    blob=input;memset(ram,0xcc,sizeof(ram));hunt_load_background(field);
    memcpy(out+7680,ram+0x2000,7680);
    draw_hunter(field->hunter_x,field->hunter_y,field->aim,0);
    memcpy(out,ram,7680);
}
'''
 cases=json.loads((ROOT/'tests/fixtures/hunt_field_original.json').read_text())['cases']
 with tempfile.TemporaryDirectory() as d:
  c=Path(d)/'stream.c';c.write_text(wrapper);so=Path(d)/'stream.so'
  subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),str(c),str(ROOT/'hunt_field.c'),str(ROOT/'hunt_random.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));byte=C.POINTER(C.c_uint8)
  lib.OregonHuntFieldInitialize.argtypes=[C.POINTER(Field),byte,C.c_uint8]
  lib.OregonHuntRandomSeed.argtypes=[byte,byte,C.c_uint16]
  lib.load_background.argtypes=[byte,C.POINTER(Field),byte]
  blob=(ROOT/'data/generated/runtime/UZEBLOB.BIN').read_bytes();data=(C.c_uint8*len(blob)).from_buffer_copy(blob)
  S=C.c_uint8*6;B=C.c_uint8*5
  for case in cases:
   state=S();lib.OregonHuntRandomSeed(state,B.from_buffer_copy(bytes.fromhex(case['basic'])),case['timer']);f=Field()
   lib.OregonHuntFieldInitialize(C.byref(f),state,case['region']);out=(C.c_uint8*15360)();lib.load_background(data,C.byref(f),out)
   assert hashlib.sha256(bytes(out[:7680])).hexdigest()==case['initial_hgr_sha256'],case
 report={'status':'PASS','original_hgr_images':len(cases),'regions':5,'pixel_bytes_compared':len(cases)*7680,
  'scope':'Production C background and initial hunter rendering match original E56C HGR bytes; moving sprites/collisions remain separate'}
 (ROOT/'tests/results/hunt_background_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
