#!/usr/bin/env python3
"""Full original winter travel scans, nested rest and snowbound recovery."""
import ctypes as C,gzip,hashlib,json,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from verify_survival_rules import assert_survival
from verify_river_branches import ROOT,party_from_source
from party_wire import Party
from applesoft_float import encode,decode
FIXTURE=ROOT/'tests/fixtures/snowbound_original.json.gz'
NOTICE=C.CFUNCTYPE(C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint16))
HOOK=C.CFUNCTYPE(None,C.POINTER(Party),C.c_uint8,C.c_uint8)
@contextmanager
def snow_library():
 with tempfile.TemporaryDirectory(prefix='oregon-snow-')as d:
  wrapper=Path(d)/'trace.c';wrapper.write_text('''#include "party_state.h"
void (*snow_hook)(OregonPartyState*,uint8_t,uint8_t);
void __real_OregonDailyAdvance(OregonPartyState*,uint8_t,uint8_t);
void __wrap_OregonDailyAdvance(OregonPartyState*p,uint8_t rest,uint8_t acute){__real_OregonDailyAdvance(p,rest,acute);if(snow_hook)snow_hook(p,rest,acute);}
''');so=Path(d)/'snow.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),*[str(ROOT/n)for n in ('daily_sim.c','journey_events.c','oregon_float.c','oregon_random.c','grave_game.c')],str(wrapper),'-Wl,--wrap=OregonDailyAdvance','-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party);lib.OregonDailyAdvance.argtypes=[ptr,C.c_uint8,C.c_uint8];lib.OregonJourneyBeginLeg.argtypes=[ptr];lib.OregonJourneyEvents.argtypes=[ptr,NOTICE];lib.OregonJourneySetNotice.argtypes=[NOTICE];lib.OregonJourneyProbabilities.argtypes=[ptr,C.POINTER((C.c_uint8*5)*15)];yield lib

def assert_snow(p,state,rest=False):
 assert_survival(p,state,rest)
 ox=state['arrays']['I']['values'][2];assert bool(p.simulation_flags&1)==bool(ox%1),(p.simulation_flags,ox)

def matrix(state):return [encode(n)for n in state['arrays']['RE']['values'][:15]]

def main():
 f=json.loads(gzip.decompress(FIXTURE.read_bytes()));events=[];nested=[]
 with snow_library()as lib:
  p=party_from_source(f['rests'][0]['before']['state']);rest_days=0
  for block in f['rests']:
   assert_snow(p,block['before']['state']);count=int(block['before']['state']['scalars']['SD'])
   for _ in range(count):lib.OregonDailyAdvance(C.byref(p),1,0);rest_days+=1
   assert_snow(p,block['after']['state'])
  p=party_from_source(f['prepared']['state']);lib.OregonJourneyBeginLeg(C.byref(p));nested_total=0;current_thresholds=((C.c_uint8*5)*15).in_dll(lib,'oregon_event_thresholds')
  @HOOK
  def after_day(ptr,rest,acute):nested.append((Party.from_buffer_copy(bytes(ptr.contents)),rest,acute,[bytes(n)for n in current_thresholds]))
  C.c_void_p.in_dll(lib,'snow_hook').value=C.cast(after_day,C.c_void_p).value
  @NOTICE
  def notice(kind,subject,value,loss):events.append(dict(kind=kind,subject=subject,value=value,date=[p.year,p.month,p.day]));return 1
  lib.OregonJourneySetNotice(notice)
  for i,g in enumerate(f['groups']):
   try:
    assert_snow(p,g['before']['state']);thresholds=((C.c_uint8*5)*15)();lib.OregonJourneyProbabilities(C.byref(p),C.byref(thresholds));expected=g['before']['state']['arrays']['RE']['values'];assert [bytes(n)for n in thresholds]==[encode(n)for n in expected[:15]],(len(expected),[(j,bytes(a).hex(),encode(b).hex())for j,(a,b)in enumerate(zip(thresholds,expected))if bytes(a)!=encode(b)])
    nested.clear();acute=lib.OregonJourneyEvents(C.byref(p),notice);assert len(nested)==len(g['nested'])==len(g['nested_scans']),(len(nested),len(g['nested']))
    for (q,rest,hr,thresholds),e,scan in zip(nested,g['nested'],g['nested_scans']):
     assert rest==1 and hr==0;assert_snow(q,e['state'],True);assert thresholds==matrix(scan['state'])
    assert [bytes(n)for n in current_thresholds]==matrix(g['scanned']['state'])
    assert_snow(p,g['scanned']['state']);assert acute==int(g['scanned']['state']['scalars']['HR']);lib.OregonDailyAdvance(C.byref(p),0,acute);assert_snow(p,g['after']['state']);nested_total+=len(nested)
   except AssertionError as error:raise AssertionError(('outer travel day',i+1,error))from error
  assert not p.simulation[5][0];bound=[e for e in events if e['kind']==0];blizzards=[e for e in events if e['kind']==6];assert len(bound)==f['snowbound_events']and len(blizzards)==6
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),provisioning_rest_days=rest_days,travel_days=len(f['groups']),nested_rest_days=nested_total,matched_day_endpoints=len(f['groups'])+nested_total,event_scan_threshold_matrices=len(f['groups'])*2+nested_total,snowbound_delays=bound,blizzards=blizzards,events=events,final_date=[p.year,p.month,p.day],final_food=p.items[6],final_rng=bytes(p.random_state).hex(),full_stored_numeric_rng_inventory_actor_cache_state_exact=True,scope=f['scope']+' Native preparation rest and winter travel are separate labeled initial windows; no later state replacement within either. Nested source P=0/D=0 is normalized to native rest semantics; all restored scan and outer-day fields compare exactly.')
 (ROOT/'tests/results/snowbound_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
