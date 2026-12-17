#!/usr/bin/env python3
"""Source boundary checks for medical, cached factors and fractional oxen."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
from party_wire import Party,sample_party
from applesoft_float import decode
ROOT=Path(__file__).resolve().parents[1]
def main():
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'rules.so'
  subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',*[str(ROOT/x) for x in ('daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c','raft_game.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party)
  for name in ('OregonDailyEnsure','OregonJourneyFinishDrowning','OregonRaftBegin'):getattr(lib,name).argtypes=[ptr]
  lib.OregonDailyRefreshFactors.argtypes=[ptr,C.c_uint8]
  lib.OregonDailyAdvance.argtypes=[ptr,C.c_uint8,C.c_uint8]
  lib.OregonDailyRiverAdvance.argtypes=[ptr,C.c_uint8]
  lib.OregonPartyRandomRange.argtypes=[ptr,C.c_uint16];lib.OregonPartyRandomRange.restype=C.c_uint16
  lib.OregonBarlowToll.argtypes=[ptr];lib.OregonBarlowToll.restype=C.c_uint32
  random_type=C.CFUNCTYPE(C.c_uint16,ptr)
  lib.OregonDailyChooseWeather.argtypes=[ptr,random_type]
  live=random_type(('OregonPartyRandom16',lib))
  def party():
   p=sample_party();p.landmark=3;p.next_landmark=4;p.month=7;p.day=1;p.leg_md=12
   p.weather_ready=1;p.weather=5;p.temperature=5;p.precip=0
   p.random_state[:]=bytes.fromhex('806fc5089f');p.random_ready=1
   p.health=139;p.fatigue_q8=25600;p.items[6]=0
   p.condition[:]=[1]*5;p.duration[:]=[10]*5
   lib.OregonDailyRefreshFactors(C.byref(p),0);return p
  # GOSUB 650 is explicit. Clothing/trade inventory changes alone retain OP/FC/BS.
  p=party();old=bytes(p.cached_clothing);speed=p.cached_speed_q8
  p.items[1]=100;p.items[0]=1
  assert bytes(p.cached_clothing)==old and p.cached_speed_q8==speed
  lib.OregonDailyRefreshFactors(C.byref(p),0)
  assert decode(bytes(p.cached_clothing))==20 and p.cached_speed_q8==1536
  # Half strength and END/FLOAT rounding use the same single half-ox bit.
  p=party();p.items[0]=3;p.simulation_flags|=1
  lib.OregonDailyRefreshFactors(C.byref(p),0);assert p.cached_speed_q8==5376
  assert lib.OregonBarlowToll(C.byref(p))==140
  lib.OregonRaftBegin(C.byref(p));assert p.items[0]==4 and not p.simulation_flags&1
  # Illness/death after health calculation consumes precisely the two 10300/
  # 11500 draws. A rest-time death refreshes BS with source P=0 and caps H105.
  p=party();expected=Party.from_buffer_copy(bytes(p))
  lib.OregonDailyChooseWeather(C.byref(expected),live)
  kind=3+lib.OregonPartyRandomRange(C.byref(expected),6)
  who=(lib.OregonPartyRandomRange(C.byref(expected),5)+1)%5;who=who or 1
  names=[n.value for n in p.names];names[who],names[4]=names[4],names[who]
  lib.OregonDailyAdvance(C.byref(p),1,0)
  assert p.alive==15 and p.phase==0 and [n.value for n in p.names]==names
  assert decode(bytes(p.simulation[0]))==105 and p.cached_speed_q8==1536
  assert p.cached_food==8 and bytes(p.random_state)==bytes(expected.random_state)
  assert p.day==2 and p.items[6]==0
  # River W1 suppresses this medical follow-up, including the extra RNG draws.
  q=party();expected=Party.from_buffer_copy(bytes(q));lib.OregonDailyChooseWeather(C.byref(expected),live)
  lib.OregonDailyRiverAdvance(C.byref(q),1)
  assert q.alive==31 and q.health==139 and bytes(q.random_state)==bytes(expected.random_state)
  # A new illness starts duration10 after the day's condition decrement.
  q=party();q.condition[:]=[0]*5;q.duration[:]=[0]*5
  lib.OregonDailyAdvance(C.byref(q),1,0)
  assert q.alive==31 and q.health==139 and q.condition[who]==kind and q.duration[who]==10
  # 3504's direct TOMB call intentionally retains pre-crossing factors. Its
  # reset of L1 allows a swapped-in drowned member to be processed as well.
  q=party();q.condition[:]=[0,-2,3,-2,-2];q.duration[:]=[0,1,2,3,4]
  cache=(q.cached_speed_q8,q.cached_food,bytes(q.cached_clothing))
  lib.OregonJourneyFinishDrowning(C.byref(q))
  assert q.alive==3 and [n.value for n in q.names[:2]]==[b'ALICE',b'Clara']
  assert list(q.condition)==[0,3,-1,-1,-1] and q.health==105
  assert cache==(q.cached_speed_q8,q.cached_food,bytes(q.cached_clothing))
  q=party();q.alive=1;q.condition[:]=[-2,-1,-1,-1,-1]
  lib.OregonJourneyFinishDrowning(C.byref(q));assert q.alive==0 and q.phase==3
 report={'status':'PASS','medical_followup':'source 3235/10300/11500 boundaries','river_medical_suppression':'PASS',
  'rest_death_cached_speed':'PASS: P=0 during GOSUB 650','river_drowning_compaction':'PASS: direct TOMB, factors retained',
  'half_ox_strength_and_endgame_rounding':'PASS','scope':'Production C source boundary checks; these are not additional original TAS branch captures'}
 (ROOT/'tests/results/medical_factors_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
