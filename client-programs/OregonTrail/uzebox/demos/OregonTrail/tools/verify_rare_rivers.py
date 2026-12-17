#!/usr/bin/env python3
"""Production river rules versus complete original rare/rejected crossings."""
import ctypes as C,gzip,hashlib,json
from verify_river_branches import ROOT,river_library,party_from_source,assert_state
from verify_river_game import Geometry,Outcome,Stroke
from applesoft_float import encode
FIXTURE=ROOT/'tests/fixtures/rare_rivers_original.json.gz'
TEXT={0:'You made the crossing successfully.',1:'It was a muddy crossing, but you did not get stuck.',2:'You become stuck in the mud.  Lose 1 day.',6:'Your supplies got wet.  Lose 1 day.',9:'You had no trouble floating the wagon across.',13:'The ferry broke loose from moorings. You lose:'}
def main():
 f=json.loads(gzip.decompress(FIXTURE.read_bytes()));results=[]
 with river_library()as lib:
  for case in f['cases']:
   phases=case['phases'];spec=case['spec'];p=party_from_source(phases['river'][0]['state']);menus=phases['menu'];assert_state(p,menus[0]['state']);rejected=[]
   for i in range(spec['camps']):lib.OregonDailyRiverAdvance(C.byref(p),1);assert_state(p,menus[i+1]['state'])
   method_cursor=0;out=Outcome();arg=1
   for i,(method,answer)in enumerate(spec['choices']):
    entry=phases['method'][method_cursor];method_cursor+=1;assert_state(p,entry['state']);g=Geometry();assert lib.OregonRiverMeasure(C.byref(p),C.byref(g));s=entry['state']['scalars'];assert g.depth_tenths==round(s['RD']*10)and g.width==int(s['RW'])and bytes(g.speed)==encode(s['RS'])
    accepted=True;arg=1
    if method==3 and g.depth_tenths>=25:
     arg=1+lib.OregonJourneyRandomAmount(C.byref(p),5,0)
     if answer=='N':accepted=False
     else:assert answer=='Y';assert_state(p,phases['method'][method_cursor]['state']);method_cursor+=1
    if accepted:accepted=bool(getattr(lib,'OregonRiver'+('Ford','Float','Ferry')[method-1])(C.byref(p),C.byref(g),arg,C.byref(out)))
    if i<len(spec['choices'])-1:
     assert not accepted;assert_state(p,menus[spec['camps']+i+1]['state']);rejected.append(dict(method=method,answer=answer,depth_tenths=g.depth_tenths,rng=bytes(p.random_state).hex()));continue
    assert accepted and out.message==spec['message'];assert phases['resolved'][0]['state']['scalars']['A$']==TEXT[out.message];assert_state(p,phases['resolved'][0]['state'],True)
   assert method_cursor==len(phases['method']);lost=bool(phases['resolved'][0]['state']['scalars']['Z']);assert bool(lib.OregonRiverHasLoss(C.byref(out.loss)))==lost
   count=C.c_uint.in_dll(lib,'branch_draw_count');count.value=0;draws=(C.c_uint8*(4096*5)).in_dll(lib,'branch_draws');stroke=Stroke();step=0
   while lib.OregonRiverAnimationStep(C.byref(p),method,lost,step,C.byref(stroke)):
    step+=1
    if step==53:assert_state(p,phases['bank'][0]['state'],True)
    assert count.value<=len(case['animation_draws'])
    for j in range(count.value):assert bytes(draws[j*5:j*5+5]).hex()==case['animation_draws'][j]['seed_after'].lower(),(case['scenario'],'animation RNG',j)
   assert count.value==len(case['animation_draws']);assert_state(p,phases['animated'][0]['state'],True);lib.OregonJourneyFinishDrowning(C.byref(p));assert_state(p,phases['returned'][0]['state']);assert len(phases.get('death',[]))==out.loss.drowned_mask.bit_count()
   result=dict(scenario=case['scenario'],camp_days=spec['camps'],message=out.message,message_text=TEXT[out.message],rejected_choices=rejected,ferry_wait_days=arg if method==3 else 0,loss=list(out.loss.item),drowned_mask=out.loss.drowned_mask,animation_strokes=step,animation_rng_draws=count.value,final_date=[p.year,p.month,p.day],final_rng=bytes(p.random_state).hex(),final_items=list(p.items),survivors=p.alive.bit_count(),full_source_numeric_inventory_rng_actor_cache_state_exact=True);results.append(result);print(json.dumps(result),flush=True)
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),complete_original_histories=len(results),river_menu_states=sum(len(c['phases']['menu'])for c in f['cases']),animation_rng_draws=sum(c['animation_rng_draws']for c in results),cases=results,scope=f['scope']);(ROOT/'tests/results/rare_rivers_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
