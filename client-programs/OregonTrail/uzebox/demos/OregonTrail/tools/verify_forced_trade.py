#!/usr/bin/env python3
"""Check PART/4000 interruption and forced replacement source boundaries."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,sample_party
from verify_daily_sim import from_vector
ROOT=Path(__file__).resolve().parents[1]
def main():
 vectors=json.loads((ROOT/'tests/fixtures/daily_original.json').read_text())['vectors'];calls=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['calls'];seed=next(c['seed_after'] for c in calls if c['line']=='1000')
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'flow.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',*[str(ROOT/n) for n in ('journey_events.c','grave_game.c','daily_sim.c','oregon_float.c','oregon_random.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party);callback=C.CFUNCTYPE(C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint16))
  lib.OregonJourneyEvents.argtypes=[ptr,callback];lib.OregonDailyAdvance.argtypes=[ptr,C.c_uint8,C.c_uint8]
  lib.OregonJourneyResolveBlock.argtypes=[ptr];lib.OregonJourneyCanTravel.argtypes=[ptr]
  for blocked in (False,True):
   p=from_vector(vectors[0]['before']);p.random_state[:]=bytes.fromhex(seed);p.random_ready=1
   quiet=callback(lambda *args:0);acute=lib.OregonJourneyEvents(C.byref(p),quiet);lib.OregonDailyAdvance(C.byref(p),0,acute)
   if blocked:p.items[3]=p.items[4]=p.items[5]=0
   distance=bytes(p.simulation[5]);tape=[]
   @callback
   def notice(kind,subject,value,losses):
    tape.append((kind,subject,value));return 0 if kind==9 else 0 if blocked else 128
   acute=lib.OregonJourneyEvents(C.byref(p),notice)
   assert tape==[(9,5,0),(12 if blocked else 11,5,0)],tape
   assert p.day==3 and bytes(p.simulation[5])==distance
   assert p.simulation_flags&8 and not p.simulation_flags&16 and p.pending_acute==acute==0
   assert p.blocked_item==(6 if blocked else 0)
   # Same RNG as the original captured repair-rest day; stopping here must
   # not consume the remaining event draws or the pending travel weather.
   assert bytes(p.random_state).hex()==vectors[1]['random_after_weather']
   if blocked:
    assert not lib.OregonJourneyCanTravel(C.byref(p))
    unchanged=bytes(p);lib.OregonJourneyResolveBlock(C.byref(p));assert bytes(p)==unchanged
    p.items[5]=2;lib.OregonJourneyResolveBlock(C.byref(p));assert not p.blocked_item and p.items[5]==1
   assert lib.OregonJourneyCanTravel(C.byref(p))
  p=sample_party();p.items[0]=0;assert not lib.OregonJourneyCanTravel(C.byref(p)) and p.blocked_item==1
  lib.OregonJourneyResolveBlock(C.byref(p));assert p.blocked_item==1
  p.simulation_flags|=1;lib.OregonJourneyResolveBlock(C.byref(p));assert not p.blocked_item and lib.OregonJourneyCanTravel(C.byref(p))
  p.simulation_flags|=8;p.pending_acute=20;lib.OregonDailyAdvance(C.byref(p),1,0);assert p.pending_acute==0 and p.simulation_flags&8
 report={'status':'PASS','forced_spare':'PART.LIB decline/no spare, one rest day, stop remaining event draws, consume one acquired replacement','zero_oxen':'whole+half strength blocks/re-enables travel','event_return':'pause before outer physiology; same captured rest-day RNG','scope':'Original BASIC source boundaries and captured first repair-rest RNG; alternate menu paths still need original full-run captures'}
 (ROOT/'tests/results/forced_trade_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
