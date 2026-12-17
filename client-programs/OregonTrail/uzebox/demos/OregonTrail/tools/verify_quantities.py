#!/usr/bin/env python3
"""Compare production raft/event quantities with original-ROM expression cases."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,sample_party
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=json.loads((ROOT/'tests/fixtures/quantity_original.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  wrapper=Path(d)/'quantities.c';wrapper.write_text('#include "raft_game.c"\nuint16_t TestRaftQuantity(OregonPartyState *p,uint16_t n,uint8_t sample,uint8_t one){return random_value(p,n,sample,one);}\n')
  so=Path(d)/'quantity.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),str(wrapper),*[str(ROOT/n) for n in ('daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party);lib.TestRaftQuantity.argtypes=[ptr,C.c_uint16,C.c_uint8,C.c_uint8];lib.TestRaftQuantity.restype=C.c_uint16
  lib.OregonJourneyRandomAmount.argtypes=[ptr,C.c_uint16,C.c_uint8];lib.OregonJourneyRandomAmount.restype=C.c_uint16
  for case in source['cases']:
   p=sample_party();p.random_ready=1;p.random_state[:]=bytes.fromhex(case['seed']);mode=case['mode']
   result=lib.OregonJourneyRandomAmount(C.byref(p),case['scale'],case['half']) if mode==3 else lib.TestRaftQuantity(C.byref(p),case['scale'],int(mode<2),int(mode!=0))
   assert result==case['result'],(case,result)
   assert bytes(p.random_state).hex()==case['after'],case
 report={'status':'PASS','original_rom_quantity_cases':len(source['cases']),'scope':source['scope']}
 (ROOT/'tests/results/quantities_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
