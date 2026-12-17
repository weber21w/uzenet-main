#!/usr/bin/env python3
"""Verify production field placement against original regional initializers."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class Scenery(C.Structure):_fields_=[('type',C.c_uint8),('x',C.c_uint8),('y',C.c_uint8)]
class Field(C.Structure):_pack_=1;_fields_=[('hunter_x',C.c_uint16),('hunter_y',C.c_uint8),('aim',C.c_uint8),('count',C.c_uint8),('scenery',Scenery*8)]
def main():
 source=json.loads((ROOT/'tests/fixtures/hunt_field_original.json').read_text());S=C.c_uint8*6;B=C.c_uint8*5
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'field.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'hunt_random.c'),str(ROOT/'hunt_field.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.OregonHuntFieldInitialize.argtypes=[C.POINTER(Field),C.POINTER(C.c_uint8),C.c_uint8]
  lib.OregonHuntSceneryHeight.argtypes=[C.c_uint8];lib.OregonHuntSceneryHeight.restype=C.c_uint8
  lib.OregonHuntRandomSeed.argtypes=[C.POINTER(C.c_uint8),C.POINTER(C.c_uint8),C.c_uint16]
  lib.OregonHuntRandomRange.argtypes=[C.POINTER(C.c_uint8),C.c_uint16];lib.OregonHuntRandomRange.restype=C.c_uint16
  for case in source['cases']:
   state=S();lib.OregonHuntRandomSeed(state,B.from_buffer_copy(bytes.fromhex(case['basic'])),case['timer']);f=Field()
   lib.OregonHuntFieldInitialize(C.byref(f),state,case['region'])
   boxes=[[s.x,s.y,s.x+41,s.y+lib.OregonHuntSceneryHeight(s.type)-1] for s in f.scenery[:f.count]]
   assert boxes==case['scenery_boxes'],(case,boxes)
   assert [f.hunter_x,f.hunter_y]==case['hunter'] and f.aim==case['aim']
   retry=[lib.OregonHuntRandomRange(state,7)|1 for _ in range(2)]
   assert retry==case['retry'] and bytes(state).hex()==case['rng'],case
 report={'status':'PASS','original_initializers':len(source['cases']),'regions':5,'scope':source['scope'],'linked_to_release':True}
 (ROOT/'tests/results/hunt_field_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
