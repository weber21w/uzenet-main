#!/usr/bin/env python3
"""Execute the production resident UI decoder and compare ordered original calls."""
import ctypes as C,json,re,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=(ROOT/'startup_flow.c').read_text();a=source.index('static void draw_ui_line_set(uint16_t rel){');b=source.index('\nstatic uint16_t cached_text_lookup',a);decoder=source[a:b]
 wrapper='''#include <stdint.h>
#include <string.h>
#include "data/generated/sd/runtime_cache.inc"
#include "data/generated/runtime/runtime_blob.inc"
static const uint8_t *blob;
uint16_t calls[4096][6];unsigned count;
static void emit(uint16_t op,uint16_t x,uint16_t y,uint16_t a,uint16_t b,uint16_t c){uint16_t v[6]={op,x,y,a,b,c};memcpy(calls[count++],v,sizeof(v));}
static void OregonCacheRead(uint16_t offset,void *out,uint16_t n){memcpy(out,blob+(uint16_t)(offset-OTCACHE_UZEBLOB_OFFSET),n);}
static void OregonUiPrintC(uint8_t x,uint8_t y,uint16_t text,uint8_t inv){emit(0,x,y,text,inv,0);}
static void OregonUiPrintCenteredC(uint8_t y,uint16_t text,uint8_t inv){emit(1,0,y,text,inv,0);}
static void OregonUiMeccPrintC(uint16_t x,uint8_t y,uint16_t text,uint8_t space,uint8_t inv){emit(2,x,y,text,space,inv);}
static void OregonUiMeccPrintCenteredC(uint8_t y,uint16_t text,uint8_t space,uint8_t inv){emit(3,0,y,text,space,inv);}
static void OregonUiFillByteRect(uint8_t x,uint8_t y,uint8_t w,uint8_t h,uint8_t value){emit(4,x,y,w,h,value);}
static void OregonUiPutChar(uint8_t x,uint8_t y,uint8_t ch,uint8_t inv){emit(5,x,y,ch,inv,0);}
static void OregonUiDrawFlourish(uint8_t y){emit(6,0,y,0,0,0);}
static void OregonUiClear(void){emit(7,0,0,0,0,0);}
static void OregonUiDrawFirstTitle(uint8_t y){emit(8,0,y,0,0,0);}
'''+decoder+'''
void draw(const uint8_t *input,uint16_t offset){blob=input;count=0;draw_ui_line_set(offset);}
'''
 sets=json.loads((ROOT/'data/runtime/ui_line_sets.json').read_text());audit=json.loads((ROOT/'data/runtime/ui_command_migration.json').read_text())
 defines={k:int(v) for k,v in re.findall(r'#define (\w+) (\d+)u',(ROOT/'data/generated/runtime/runtime_blob.inc').read_text())}
 def expected(r):
  k=r[0]
  if k=='p':return [0,r[1],r[2],defines[r[3]],r[4],0]
  if k=='c':return [1,0,r[1],defines[r[2]],r[3],0]
  if k=='m':return [2,r[1],r[2],defines[r[3]],r[4],r[5]]
  if k=='mc':return [3,0,r[1],defines[r[2]],r[3],r[4]]
  if k=='fill':return [4]+r[1:]
  if k=='char':return [5]+r[1:]+[0]
  if k=='flourish':return [6,0,r[1],0,0,0]
  if k=='clear':return [7,0,0,0,0,0]
  if k=='title':return [8,0,r[1],0,0,0]
  raise ValueError(r)
 with tempfile.TemporaryDirectory() as d:
  p=Path(d)/'ui.c';p.write_text(wrapper);so=Path(d)/'ui.so'
  subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),str(p),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.draw.argtypes=[C.POINTER(C.c_uint8),C.c_uint16]
  blob=(ROOT/'data/generated/runtime/UZEBLOB.BIN').read_bytes();data=(C.c_uint8*len(blob)).from_buffer_copy(blob)
  count=C.c_uint.in_dll(lib,'count');calls=((C.c_uint16*6)*4096).in_dll(lib,'calls')
  for key,records in sets.items():
   lib.draw(data,defines['OTBLOB_UI_LINES_'+key+'_OFFSET']);want=list(map(expected,records))
   assert [list(calls[i]) for i in range(count.value)]==want,key
  # Fill commands must preserve all8 HGR bits while keeping width independent
  # of bit7. Includes blue/orange phases, black2 and white2, not only old fills.
  for value in range(256):
   packed=bytes((2,10,3|(value&128),2,128|(value&127),255,0,0,0,0))
   raw=(C.c_uint8*len(packed)).from_buffer_copy(packed);lib.draw(raw,0)
   assert count.value==1 and list(calls[0])==[4,2,10,3,2,value],value
  fixes=json.loads((ROOT/'data/runtime/ui_style_fixes.json').read_text())['overrides']
  for group in audit['groups']:
   key=group['id']
   if key in fixes:
    assert group['records']==fixes[key]['before'],key
    assert sets[key]==fixes[key]['after'],key
   else:assert sets[key]==group['records'],key
 report={'status':'PASS','sets':len(sets),'ordered_ui_calls':sum(map(len,sets.values())),'migrated_call_groups':len(audit['groups']),
  'full_hgr_fill_byte_values':256,
  'scope':'Actual C decoder preserves the ordered coordinates, text offsets, colors, characters and drawing operations of the reviewed migration catalog'}
 (ROOT/'tests/results/ui_commands_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
