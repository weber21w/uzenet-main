#!/usr/bin/env python3
"""Check full-precision trade calculations and fractional-ox acceptance."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,sample_party
from verify_trade_game import Offer,ROOT
from applesoft_float import encode
def main():
 source=json.loads((ROOT/'tests/fixtures/trade_math_original.json').read_text())
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'trade.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',*[str(ROOT/n) for n in ('trade_game.c','oregon_float.c','daily_sim.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.OregonTradePrepare.argtypes=[C.POINTER(Party),C.POINTER(Offer)];lib.OregonTradeAccept.argtypes=[C.POINTER(Party),C.POINTER(Offer)]
  accepted=0
  for case in source['cases']:
   p=sample_party();p.items[:]=case['items'];p.simulation_flags=case['half'];p.random_state[:]=bytes.fromhex(case['seed']);p.random_ready=1;o=Offer()
   lib.OregonTradePrepare(C.byref(p),C.byref(o));actual={n:getattr(o,n) for n,_ in o._fields_}
   assert actual==case['offer'],(case,actual)
   assert bytes(p.random_state).hex()==case['rng_after'],case
   if o.status==2:
    items=list(p.items);expected=items[:];expected[o.give_item]+=int(o.give_item==0 and case['half']);expected[o.give_item]-=o.give_count;expected[o.receive_item]+=o.receive_count
    assert lib.OregonTradeAccept(C.byref(p),C.byref(o)) and list(p.items)==expected
    assert bytes(p.cached_clothing)==encode(expected[1]/5),(case,'GOSUB650 OP')
    assert bool(p.simulation_flags&1)==bool(case['half'] and o.give_item!=0)
    accepted+=1
 report={'status':'PASS','original_rom_offers':len(source['cases']),'accepted_offers':accepted,'scope':source['scope'],'accepted_trade_refreshes_factors':True}
 (ROOT/'tests/results/trade_math_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
