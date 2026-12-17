#!/usr/bin/env python3
"""Compare the production C IMA decoder and store payload to original IMAGE."""
import ctypes as C,gzip,hashlib,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 fixture=json.loads(gzip.decompress((ROOT/'tests/fixtures/ima_original.json.gz').read_bytes()))
 flow=(ROOT/'startup_flow.c').read_text()
 # Compile verbatim production functions; no duplicate C decoder in this test.
 reader=flow[flow.index('typedef struct CachedPckReader'):flow.index('static void cached_pck_emit')]
 decoder=flow[flow.index('static uint16_t cached_u16'):flow.index('static void draw_prairie_bitmap')]
 stub='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#define A2HGR_BYTES_PER_ROW 40u
#define A2HGR_HEIGHT 192u
static uint8_t source[65536],screen[7680];
static void OregonCacheRead(uint16_t a,void *p,uint16_t n){assert((uint32_t)a+n<=65536);memcpy(p,source+a,n);}
static uint8_t A2HgrFramebufferBank(void){return 0;}
static uint16_t A2HgrFramebufferAddress(void){return 0;}
static void SpiRamWriteU8(uint8_t bank,uint16_t a,uint8_t value){assert(!bank && a<7680);screen[a]=value;}
'''
 with tempfile.TemporaryDirectory() as d:
  src=Path(d)/'ima.c';so=Path(d)/'ima.so';src.write_text(stub+reader+decoder+'''\nint Draw(const uint8_t *bytes,uint16_t length,uint8_t index,uint8_t x,uint8_t y,uint8_t *out){memcpy(source,bytes,length);memset(screen,0,7680);int ok=draw_cached_ima_bitmap(0,length,index,x,y);memcpy(out,screen,7680);return ok;}\n''')
  subprocess.run(['cc','-Wall','-Wextra','-Werror','-shared','-fPIC',str(src),'-o',str(so)],check=True);lib=C.CDLL(str(so));lib.Draw.argtypes=[C.POINTER(C.c_uint8),C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint8)]
  for filename,digest in fixture['files'].items():assert hashlib.sha256((ROOT/'reference/extracted/side1'/filename).read_bytes()).hexdigest()==digest
  for case in fixture['cases']:
   data=(ROOT/'reference/extracted/side1'/case['file']).read_bytes();out=(C.c_uint8*7680)();assert lib.Draw((C.c_uint8*len(data)).from_buffer_copy(data),len(data),case['index'],case['byte_x'],case['y'],out)
   assert hashlib.sha256(bytes(out)).hexdigest()==case['hgr_sha256'],case
  placements=fixture['placements'];names={1:'food',4:'cloth',5:'ammo'}
  for case in placements:
   if case['file']=='OREGON.IMA':data=(ROOT/f'data/generated/scene/store_{names[case["index"]]}.hgrrow').read_bytes()
   elif case['file']=='PRAIRIE.IMA':
    raw=(ROOT/'data/generated/scene/prairie_wagons.hgrrow').read_bytes();data=raw[case['index']*336:(case['index']+1)*336]
   elif case['index'] in (1,2,4):
    filename={1:'FIRST_TITLE_STRIP.hgr',2:'FIRST_FLOURISH_STRIP.hgr',4:'FIRST_TOP_TEN_STRIP.hgr'}[case['index']]
    raw=(ROOT/'data/generated/startup'/filename).read_bytes();data=bytes(raw[y*40+case['x']//7+x] for y in range(case['height']) for x in range(case['width']))
   else:
    data=(ROOT/'reference/extracted/side1/FIRST.IMA').read_bytes();out=(C.c_uint8*7680)();assert lib.Draw((C.c_uint8*len(data)).from_buffer_copy(data),len(data),case['index'],case['x']//7,case['y'],out)
    data=bytes(out[(case['y']+yy)*40+case['x']//7+bx] for yy in range(case['height']) for bx in range(case['width']))
   assert hashlib.sha256(data).hexdigest()==case['crop_sha256'],case
 report=dict(status='PASS',original_image_draws=len(fixture['cases']),hgr_bytes_compared=7680*len(fixture['cases']),source_placements=len(placements),placements_also_matching_original_tas=sum(bool(c['original_tas_snapshot']) for c in placements),scope=fixture['scope'])
 (ROOT/'tests/results/ima_decoder.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
