#!/usr/bin/env python3
"""Verify production LF rules against original arithmetic/source branch fixtures."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,sample_party
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=json.loads((ROOT/'tests/fixtures/lost_found_original.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  wrapper=Path(d)/'lf.c';wrapper.write_text('#include "journey_events.c"\nvoid TestLostFound(OregonPartyState *p,uint8_t kind,OregonEventNotice notice){lost_found(p,notice,kind);}\n')
  so=Path(d)/'lf.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),str(wrapper),*[str(ROOT/n) for n in ('daily_sim.c','oregon_float.c','oregon_random.c','grave_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));callback=C.CFUNCTYPE(C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint16));lib.TestLostFound.argtypes=[C.POINTER(Party),C.c_uint8,callback]
  for case in source['cases']:
   p=sample_party();p.items[:]=case['items'];p.simulation_flags=case['half'];p.random_ready=1;p.random_state[:]=bytes.fromhex(case['seed']);seen=[]
   @callback
   def notice(kind,subject,value,loss):seen.append((kind,list(loss[:7])));return 0
   lib.TestLostFound(C.byref(p),case['kind'],notice)
   assert list(p.items)==case['after'],(case,list(p.items))
   assert p.simulation_flags&1==case['after_half'],case
   assert bytes(p.random_state).hex()==case['rng_after'],(case,bytes(p.random_state).hex())
   assert seen==[(case['kind'],case['loss'])],(case,seen)
 report={'status':'PASS','original_rom_lost_found_cases':len(source['cases']),'scope':source['scope']}
 (ROOT/'tests/results/lost_found_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
