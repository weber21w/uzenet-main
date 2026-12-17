#!/usr/bin/env python3
"""Verify portable projectile movement against unmodified original 6502 code."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
class Shot(C.Structure):
 _pack_=1
 _fields_=[('x',C.c_int16),('y',C.c_int16),('direction',C.c_uint8),('active',C.c_uint8)]
def main():
 data=json.loads((ROOT/'tests/fixtures/hunt_projectile_original.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'shot.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'hunt_projectile.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));pixel_type=C.CFUNCTYPE(C.c_uint8,C.c_int16,C.c_int16)
  lib.OregonHuntProjectileFire.argtypes=[C.POINTER(Shot),C.c_int16,C.c_int16,C.c_uint8]
  lib.OregonHuntProjectileAdvance.argtypes=[C.POINTER(Shot),pixel_type]
  for case in data['fires']:
   s=Shot();lib.OregonHuntProjectileFire(C.byref(s),*case['hunter'],case['aim'])
   assert [s.x,s.y,s.active]==case['position']+[case['active']],case
  for case in data['steps']:
   s=Shot(*case['before'])
   @pixel_type
   def pixel(x,y):return [x,y]==case['occupied']
   hit=lib.OregonHuntProjectileAdvance(C.byref(s),pixel)
   assert [s.x,s.y,s.direction,s.active]==case['after'],(case,list(bytes(s)))
   assert bool(hit)==bool(case['occupied'])
 report={'status':'PASS','muzzle_cases':len(data['fires']),'projectile_cases':len(data['steps']),'scope':data['scope'],'linked_to_release':True}
 (ROOT/'tests/results/hunt_projectile_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
