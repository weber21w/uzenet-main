#!/usr/bin/env python3
"""Check original grave records, crossing thresholds and terminal persistence."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,sample_party
from applesoft_float import encode
ROOT=Path(__file__).resolve().parents[1]
class Grave(C.Structure):
 _pack_=1
 _fields_=[('route',C.c_uint16),('remaining',C.c_uint8*5),('name',C.c_char*10),('epitaph',C.c_char*30)]
def main():
 manifest=json.loads((ROOT/'data/generated/graves/manifest.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'graves.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'grave_game.c'),str(ROOT/'oregon_float.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.OregonGraveRead.argtypes=[C.c_uint8,C.c_uint8,C.POINTER(Grave)];lib.OregonGraveSave.argtypes=[C.POINTER(Party),C.c_char_p]
  lib.OregonGraveBegin.argtypes=[C.POINTER(Party)];lib.OregonGravePassed.argtypes=[C.POINTER(Party)];lib.OregonGraveNativeFault.argtypes=[C.c_int16]
  lib.OregonGraveNativeErase();original=[]
  for r in manifest['records']:
   g=Grave();lib.OregonGraveRead(r['side']-1,r['slot'],C.byref(g));original.append(bytes(g))
   assert g.route==r['route'] and bytes(g.remaining).hex()==r['remaining']
   assert g.name.decode()==r['name'] and g.epitaph.decode()==r['epitaph']
  p=sample_party();p.landmark=2;p.next_landmark=3;p.simulation[5][:]=encode(119)
  lib.OregonGraveInitialize();lib.OregonGraveBegin(C.byref(p))
  for distance,passed in [(119,False),(70,False),(69.125,False),(69,True)]:
   p.simulation[5][:]=encode(distance);assert bool(lib.OregonGravePassed(C.byref(p)))==passed
  assert lib.OregonGraveCurrent()==0
  lib.OregonGraveBegin(C.byref(p));assert not lib.OregonGravePassed(C.byref(p))
  p.names[0].value=b'ALICE';p.simulation_flags|=2;p.simulation[5][:]=encode(68.5);epitaph=b'REMEMBER THE TRAIL'
  for writes in range(262):
   lib.OregonGraveNativeErase();lib.OregonGraveNativeFault(writes);lib.OregonGraveSave(C.byref(p),epitaph)
   g=Grave();lib.OregonGraveRead(0,0,C.byref(g));assert bytes(g)==original[0],('interrupted write accepted',writes)
  lib.OregonGraveNativeErase();lib.OregonGraveSave(C.byref(p),epitaph)
  lib.OregonGraveInitialize();g=Grave();lib.OregonGraveRead(0,0,C.byref(g))
  assert g.route==302 and bytes(g.remaining)==encode(68.5) and g.name==b'ALICE' and g.epitaph==epitaph
  for side,slot,index in [(0,1,1),(1,0,2),(1,1,3)]:
   lib.OregonGraveRead(side,slot,C.byref(g));assert bytes(g)==original[index]
  p.simulation[5][:]=encode(119);lib.OregonGraveBegin(C.byref(p));p.simulation[5][:]=encode(68)
  assert lib.OregonGravePassed(C.byref(p))
  # A maximal epitaph can overlap the second fixed49-byte record. Preserve
  # the actual disk-byte effect rather than isolating the two decoded rows.
  p.names[0].value=b'ABCDEFGHI';p.simulation[5][:]=encode(68.123456789)
  lib.OregonGraveSave(C.byref(p),b'X'*24+b'00302');lib.OregonGraveRead(0,1,C.byref(g))
  assert g.route==302,'long first record did not preserve the source overlap at49'
 report={'status':'PASS','original_disk_records':4,'original_route_302_grave_miles_remaining':69.125,'threshold':'strict D<DL, next grave selected only after visit','terminal_save_roundtrip':True,'interrupted_write_positions_rejected':262,'separate_side_records':True,'scope':'Original TOMB.SEQ/BASIC semantics and actual C EEPROM persistence; raw256-byte side files retain STR$/VAL rounding and overlapping49-byte record positions'}
 (ROOT/'tests/results/graves_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
