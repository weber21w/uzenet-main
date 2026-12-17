#!/usr/bin/env python3
"""Continuous original starvation/winter/medical outcomes against production C."""
import ctypes as C,gzip,hashlib,json
from party_wire import Party
from applesoft_float import encode,decode
from verify_river_branches import ROOT,river_library,party_from_source
FIXTURE=ROOT/'tests/fixtures/survival_original.json.gz'

def assert_survival(p,v,resting=False):
 s=v['scalars'];a={k:x['values']for k,x in v['arrays'].items()}
 assert list(p.items)==list(map(int,a['I'][2:8]))+[int(s['PF'])],('inventory',list(p.items),s['PF'])
 assert bytes(p.random_state).hex()==v['random_state'],('RNG',bytes(p.random_state).hex(),v['random_state'])
 assert [p.year,p.month,p.day]==[int(s[k])for k in ('AY','AM','AD')],('date',[p.year,p.month,p.day],[s[k]for k in ('AY','AM','AD')])
 assert p.alive==(1<<int(s['NP']))-1 and p.money==round(s['MY']*20),('population/cash',p.alive,s['NP'])
 assert [n.value.decode()for n in p.names]==a['N$'],('names',[n.value.decode()for n in p.names],a['N$'])
 assert list(p.condition)==list(map(int,a['H1']))and list(p.duration)==list(map(int,a['H2'])),('conditions/durations',list(p.condition),list(p.duration),a['H1'],a['H2'])
 for i,k in enumerate(('H','AR','AS','FS','M','D')):
  if resting and k=='D':continue # Original4505 temporarily sets D=0; native rest preserves it.
  assert bytes(p.simulation[i])==encode(s[k]),(k,decode(bytes(p.simulation[i])),s[k],bytes(p.simulation[i]).hex(),encode(s[k]).hex())
 assert (p.weather,p.temperature,p.precip)==tuple(int(s.get(k)or 0)for k in ('W','TM','PP'))
 assert bytes(p.cached_clothing)==encode(s['OP'])and p.cached_speed_q8==round(s['BS']*256)and p.cached_food==int(s['FC'])and p.cached_ration==int(s['F0']),('cached factors',p.cached_speed_q8,s['BS'],p.cached_food,s['FC'])
 assert p.rations+1==int(s['R'])and p.landmark==int(s['LM'])and p.next_landmark==int(s['NM'])
 if not resting:assert p.pace+1==int(s['P'])

def main():
 f=json.loads(gzip.decompress(FIXTURE.read_bytes()));results=[]
 with river_library()as lib:
  lib.OregonDailyAdvance.argtypes=[C.POINTER(Party),C.c_uint8,C.c_uint8]
  for case in f['cases']:
   p=party_from_source(case['blocks'][0]['begin']['state']);initial_distance=bytes(p.simulation[5]);initial_pace=p.pace;days=complete=starved=snow=medical=deaths=0;max_snow=0;months=set();first_zero=None;expected_deaths=[]
   for block in case['blocks']:
    assert_survival(p,block['begin']['state'])
    for d in block['days']:
     days+=1;assert_survival(p,d['before']['state'],True);old_population=p.alive.bit_count();lib.OregonDailyAdvance(C.byref(p),1,0)
     expected=d.get('after',block.get('terminal'));assert expected is not None
     try:assert_survival(p,expected['state'],True)
     except AssertionError as error:raise AssertionError((case['scenario'],days,error))from error
     assert bytes(p.simulation[5])==initial_distance and p.pace==initial_pace
     complete+='after'in d;starved+=p.items[6]==0;snow+=bytes(p.simulation[2])!=b'\0'*5;max_snow=max(max_snow,decode(bytes(p.simulation[2])));months.add((p.year,p.month))
     if p.items[6]==0 and first_zero is None:first_zero=[p.year,p.month,p.day]
     if p.alive.bit_count()<old_population:deaths+=1;expected_deaths.append(dict(day=days,date=[p.year,p.month,p.day],survivors=p.alive.bit_count()))
    if'end'in block:assert_survival(p,block['end']['state'])
    medical+=sum(e['kind']=='medical'for e in block['events'])
   assert days==case['days']and p.alive==0 and p.phase==3 and deaths==5;assert_survival(p,case['terminal']['state'],True)
   result=dict(scenario=case['scenario'],days=days,completed_daily_updates=complete,rest_blocks=len(case['blocks']),medical_followups=medical,deaths=deaths,death_sequence=expected_deaths,first_food_exhaustion=first_zero,zero_food_days=starved,snow_days=snow,max_snow=max_snow,months=sorted(months),terminal_date=[p.year,p.month,p.day],terminal_rng=bytes(p.random_state).hex(),full_stored_numeric_inventory_rng_actor_cache_state_exact=True,no_later_state_injections=True)
   results.append(result);print(json.dumps(result),flush=True)
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),cases=results,scope=f['scope']+' Original temporary P=0/D=0 during4505 is normalized to native resting semantics; native pace/distance are separately asserted unchanged. Rest-return phases compare the restored original values.')
 (ROOT/'tests/results/survival_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
