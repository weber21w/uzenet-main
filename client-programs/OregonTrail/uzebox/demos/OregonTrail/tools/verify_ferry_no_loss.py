#!/usr/bin/env python3
"""Full original50120 source execution versus resident ferry zero-loss rules."""
import ctypes as C,hashlib,json
from verify_river_branches import ROOT,river_library,party_from_source,assert_state
from verify_river_game import Geometry,Outcome
FIXTURE=ROOT/'tests/fixtures/ferry_no_loss_original.json'
def main():
 f=json.loads(FIXTURE.read_text());assert f['synthetic_guest_state'];results=[]
 with river_library()as lib:
  for c in f['cases']:
   p=party_from_source(c['before']);p.simulation_flags|=1;p.money+=100;g=Geometry();lib.OregonRiverMeasure(C.byref(p),C.byref(g));o=Outcome();assert lib.OregonRiverFerry(C.byref(p),C.byref(g),0,C.byref(o));assert o.message==14 and not any(o.loss.item)and not o.loss.drowned_mask;assert_state(p,c['after']);assert p.simulation_flags&1;assert c['after']['scalars']['A$']=='Some trouble in crossing but nothing was lost.';results.append(dict(seed=c['seed'],final_rng=bytes(p.random_state).hex()))
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(FIXTURE.read_bytes()).hexdigest(),original_full_statement_inputs=len(results),cpu_status_starts_per_input=3,synthetic_inputs=True,complete_natural_crossings=0,message=14,full_primary_numeric_rng_inventory_actor_cache_state_exact=True,scope=f['scope']+' Native zero-day helper call isolates the same post-wait resolution, offsetting the already-paid source fare by100 five-cent units before the helper. This is not a zero-day ferry choice in actual gameplay.',cases=results);(ROOT/'tests/results/ferry_no_loss_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
