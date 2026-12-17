#!/usr/bin/env python3
"""Compare production hunter controls with continuous original6502 sequences."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from verify_hunt_field import Field,Scenery,ROOT
class Hunter(C.Structure):
 _pack_=1
 _fields_=[('x',C.c_int16),('y',C.c_uint8),('aim',C.c_uint8),('turns',C.c_uint8),('turn',C.c_int8)]+[(n,C.c_uint8) for n in ('walking','period','poll_count','move_count','phase','escape','paused')]
class Box(C.Structure):_fields_=[(n,C.c_int16) for n in ('x','y','x2','y2')]
def main():
 source=json.loads((ROOT/'tests/fixtures/hunt_hunter_original.json').read_text());fields=json.loads((ROOT/'tests/fixtures/hunt_field_original.json').read_text())['cases'];count=0
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'hunter.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'hunt_hunter.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));callback=C.CFUNCTYPE(C.c_uint8,C.POINTER(Box));lib.OregonHuntHunterTick.argtypes=[C.POINTER(Hunter),C.c_uint8,callback]
  for case in source['cases']:
   boxes=fields[case['field']]['scenery_boxes']
   @callback
   def blocked(pointer):
    b=pointer.contents
    return any(b.x2>=x and b.y2>=y and x2>=b.x and y2>=b.y for x,y,x2,y2 in boxes)
   h=Hunter(*case['before'])
   for tick,(key,expected) in enumerate(case['ticks']):
    lib.OregonHuntHunterTick(C.byref(h),key,blocked)
    actual=[getattr(h,n) for n in source['state_fields']]
    assert actual==expected,(case['field'],tick,key,actual,expected)
    count+=1
 report={'status':'PASS','original_control_ticks':count,'continuous_sequences':len(source['cases']),'later_state_injections':0,'scope':source['scope']}
 (ROOT/'tests/results/hunt_hunter_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
