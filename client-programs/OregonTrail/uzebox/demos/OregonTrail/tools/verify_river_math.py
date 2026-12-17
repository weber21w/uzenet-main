#!/usr/bin/env python3
"""Check original-ROM crossing math/loss sequences, including half oxen."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party
from verify_river_game import Geometry,Outcome,ROOT
def main():
 source=json.loads((ROOT/'tests/fixtures/river_math_original.json').read_text());messages={}
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'river.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',*[str(ROOT/n) for n in ('river_game.c','daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party);lib.OregonRiverMeasure.argtypes=[ptr,C.POINTER(Geometry)]
  for name in ('Ford','Float','Ferry'):getattr(lib,'OregonRiver'+name).argtypes=[ptr,C.POINTER(Geometry),C.c_uint8,C.POINTER(Outcome)]
  for index,case in enumerate(source['cases']):
   p=Party.from_buffer_copy(bytes.fromhex(case['before']));g=Geometry();assert lib.OregonRiverMeasure(C.byref(p),C.byref(g));expected=case['geometry']
   for name,_ in g._fields_:
    if case['synthetic_shallow_rough_geometry'] and name in ('depth_tenths','bottom'):continue
    value=bytes(g.speed).hex() if name=='speed' else getattr(g,name)
    assert value==expected[name],(index,'geometry',name,value,expected[name])
   g.depth_tenths=expected['depth_tenths'];g.bottom=expected['bottom'];out=Outcome()
   result=getattr(lib,'OregonRiver'+('Ford','Float','Ferry')[case['method']-1])(C.byref(p),C.byref(g),case['argument'],C.byref(out))
   assert bool(result)==bool(case['returned']) and out.message==case['message'],(index,result,out.message,case)
   assert list(out.loss.item)==case['loss'] and out.loss.drowned_mask==case['drowned_mask'],(index,'loss',list(out.loss.item),out.loss.drowned_mask,case)
   assert bytes(p).hex()==case['after'],(index,'party',bytes(p).hex(),case)
   messages[out.message]=messages.get(out.message,0)+1
 report={'status':'PASS','composed_crossings':len(source['cases']),'outcome_counts':messages,'full_party_and_rng':True,'scope':source['scope']}
 (ROOT/'tests/results/river_math_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
