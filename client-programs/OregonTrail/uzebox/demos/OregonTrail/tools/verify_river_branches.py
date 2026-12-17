#!/usr/bin/env python3
"""Production river/rest/animation/death rules versus complete original branches."""
import ctypes as C,gzip,hashlib,json,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from party_wire import Party
from verify_daily_sim import from_vector
from verify_river_game import ROOT,Geometry,Outcome,Stroke,Loss
from applesoft_float import encode

FIXTURE=ROOT/'tests/fixtures/river_branches_original.json.gz'

def party_from_source(v):
 p=from_vector(dict(scalars=v['scalars'],arrays={k:a['values']for k,a in v['arrays'].items()}));p.money=round(v['scalars']['MY']*20);p.random_state[:]=bytes.fromhex(v['random_state']);p.random_ready=1;p.leg_month=p.month
 return p

def assert_state(p,v,inventory_food=False):
 s=v['scalars'];a={k:x['values']for k,x in v['arrays'].items()}
 items=[int(x)for x in a['I'][2:8]]+[int(a['I'][8]if inventory_food else s['PF'])]
 assert list(p.items)==items,('inventory',list(p.items),items)
 assert bytes(p.random_state).hex()==v['random_state'],('RNG',bytes(p.random_state).hex(),v['random_state'])
 assert [p.year,p.month,p.day]==[int(s[k])for k in ('AY','AM','AD')],('date',p.day,s['AD'])
 assert p.money==round(s['MY']*20)and p.alive==(1<<int(s['NP']))-1,('money/population',p.money,p.alive,s['MY'],s['NP'])
 assert [n.value.decode()for n in p.names]==a['N$'],('names',[n.value.decode()for n in p.names],a['N$'])
 assert list(p.condition)==list(map(int,a['H1']))and list(p.duration)==list(map(int,a['H2'])),('conditions/durations',list(p.condition),list(p.duration),a['H1'],a['H2'])
 for i,k in enumerate(('H','AR','AS','FS','M','D')):assert bytes(p.simulation[i])==encode(s[k]),(k,bytes(p.simulation[i]).hex(),encode(s[k]).hex())
 assert (p.weather,p.temperature,p.precip)==tuple(int(s.get(k)or 0)for k in ('W','TM','PP'))
 assert bytes(p.cached_clothing)==encode(s['OP'])and p.cached_speed_q8==round(s['BS']*256)and p.cached_food==int(s['FC'])and p.cached_ration==int(s['F0']),('cached factors',p.cached_speed_q8,s['BS'])
 assert (p.pace+1,p.rations+1,p.landmark,p.next_landmark)==tuple(int(s[k])for k in ('P','R','LM','NM'))

@contextmanager
def river_library():
 with tempfile.TemporaryDirectory(prefix='oregon-river-branches-')as d:
  wrapper=Path(d)/'trace.c';wrapper.write_text('''#include <string.h>
#include "party_state.h"
uint8_t branch_draws[4096][5];unsigned branch_draw_count;
uint16_t __real_OregonPartyRandomRange(OregonPartyState*,uint16_t);
uint16_t __wrap_OregonPartyRandomRange(OregonPartyState*p,uint16_t n){uint16_t v=__real_OregonPartyRandomRange(p,n);if(branch_draw_count<4096)memcpy(branch_draws[branch_draw_count],p->random_state,5);branch_draw_count++;return v;}
''')
  so=Path(d)/'river.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),*[str(ROOT/n)for n in ('river_game.c','daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],str(wrapper),'-Wl,--wrap=OregonPartyRandomRange','-o',str(so)],check=True)
  lib=C.CDLL(str(so));ptr=C.POINTER(Party);lib.OregonRiverMeasure.argtypes=[ptr,C.POINTER(Geometry)];lib.OregonDailyRiverAdvance.argtypes=[ptr,C.c_uint8];lib.OregonJourneyFinishDrowning.argtypes=[ptr];lib.OregonJourneyRandomAmount.argtypes=[ptr,C.c_uint16,C.c_uint8];lib.OregonJourneyRandomAmount.restype=C.c_uint16
  for n in ('Ford','Float','Ferry'):getattr(lib,'OregonRiver'+n).argtypes=[ptr,C.POINTER(Geometry),C.c_uint8,C.POINTER(Outcome)]
  lib.OregonRiverHasLoss.argtypes=[C.POINTER(Loss)];lib.OregonRiverHasLoss.restype=C.c_uint8
  lib.OregonRiverAnimationStep.argtypes=[ptr,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(Stroke)]
  yield lib

def main():
 f=json.loads(gzip.decompress(FIXTURE.read_bytes()));results=[];transitions=strokes=0
 with river_library()as lib:
  for case in f['cases']:
   phases=case['phases'];p=party_from_source(phases['river']);assert_state(p,case['menus'][0])
   for i in range(case['camp_days']):lib.OregonDailyRiverAdvance(C.byref(p),1);assert_state(p,case['menus'][i+1])
   assert_state(p,phases['method']);g=Geometry();assert lib.OregonRiverMeasure(C.byref(p),C.byref(g));s=phases['method']['scalars'];assert g.depth_tenths==round(s['RD']*10)and g.width==int(s['RW'])and bytes(g.speed)==encode(s['RS'])
   arg=1
   if case['method']==3:
    arg=1+lib.OregonJourneyRandomAmount(C.byref(p),5,0);assert arg==case['ferry_days'];assert_state(p,phases['accepted'])
   out=Outcome();assert getattr(lib,'OregonRiver'+('Ford','Float','Ferry')[case['method']-1])(C.byref(p),C.byref(g),arg,C.byref(out));assert_state(p,phases['resolved'],True)
   expected_message={'kansas-ford':7,'kansas-ferry':12,'green-ford':7,'green-float-loss':10}[case['scenario']];assert out.message==expected_message
   expected_text={7:'The river is too deep to ford.  You lose:',12:'The ferry got your party and wagon safely across.',10:'The wagon tipped over while floating.  You lose:'}[expected_message];assert phases['resolved']['scalars']['A$']==expected_text
   lost=bool(phases['resolved']['scalars']['Z']);assert bool(lib.OregonRiverHasLoss(C.byref(out.loss)))==lost
   count=C.c_uint.in_dll(lib,'branch_draw_count');count.value=0;stroke=Stroke();draws=(C.c_uint8*(4096*5)).in_dll(lib,'branch_draws');step=0
   while lib.OregonRiverAnimationStep(C.byref(p),case['method'],lost,step,C.byref(stroke)):
    step+=1
    if step==53:assert_state(p,phases['bank'],True)
    assert count.value<=len(case['animation_draws'])
    for i in range(count.value):assert bytes(draws[i*5:i*5+5]).hex()==case['animation_draws'][i]['seed_after'].lower(),(case['scenario'],'animation RND',i)
   assert count.value==len(case['animation_draws']);assert_state(p,phases['animated'],True)
   lib.OregonJourneyFinishDrowning(C.byref(p));assert_state(p,phases['returned']);assert case['death_calls']==out.loss.drowned_mask.bit_count()
   result=dict(scenario=case['scenario'],camp_days=case['camp_days'],ferry_days=case['ferry_days'],message=out.message,loss=list(out.loss.item),drowned_mask=out.loss.drowned_mask,survivors=p.alive.bit_count(),date=[p.year,p.month,p.day],food=p.items[6],rng=bytes(p.random_state).hex(),animation_strokes=step,animation_draws=count.value,source_state_phases_exact=True)
   results.append(result);transitions+=count.value;strokes+=step;print(json.dumps(result),flush=True)
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),complete_original_crossings=len(results),exact_animation_rng_transitions=transitions,animation_strokes=strokes,river_camp_days=9,ferry_wait_days=6,drownings=sum(e['drowned_mask'].bit_count()for e in results),cases=results,scope=f['scope']+' Source I(8) is compared during loss/animation before3505 copies it to PF; returned phase compares the actual synchronized PF. Native captures do not inject state after entry.')
 (ROOT/'tests/results/river_branches_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
