#!/usr/bin/env python3
"""Compare production score/category APIs with independently executed WIN rules."""
import ctypes as C,gzip,hashlib,json,random
from raft_loss_host import ROOT,loss_library
from party_wire import Party,sample_party

def main():
 path=ROOT/'tests/fixtures/score_rules_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));gen=random.Random(0x855);categories=0;old_display_mismatches=0;totals=0;half=0
 with loss_library()as lib:
  lib.OregonArrivalQuantity.argtypes=[C.POINTER(Party),C.c_uint8];lib.OregonArrivalQuantity.restype=C.c_uint32
  lib.OregonArrivalPointsScaled.argtypes=[C.POINTER(Party),C.c_uint8,C.c_uint8];lib.OregonArrivalPointsScaled.restype=C.c_uint32
  lib.OregonArrivalPoints.argtypes=[C.POINTER(Party),C.c_uint8];lib.OregonArrivalPoints.restype=C.c_uint32;lib.OregonArrivalScore.argtypes=[C.POINTER(Party)];lib.OregonArrivalScore.restype=C.c_uint32
  for i,e in enumerate(f['cases']):
   q=e['input'];p=sample_party();p.items[:]=q['items'];p.money=q['money'];p.health=q['health'];p.health_frac=q['health_frac'];p.occupation=q['occupation'];p.simulation_flags=int(q['half_ox']);masks=[m for m in range(32)if m.bit_count()==q['population']];p.alive=gen.choice(masks);before=bytes(p)
   packet=e['packet'];quantities=[packet[0],1,packet[9],sum(packet[10:13]),packet[8],packet[4]+256*packet[5],packet[6]+256*packet[7],(packet[13]+256*packet[14])*20+packet[17]//5]
   assert [lib.OregonArrivalQuantity(C.byref(p),k)for k in range(8)]==quantities,(i,'source display quantities')
   assert [lib.OregonArrivalPointsScaled(C.byref(p),k,1)for k in range(8)]==e['base_points'],(i,'base-point display')
   got=[lib.OregonArrivalPoints(C.byref(p),k)for k in range(8)];score=lib.OregonArrivalScore(C.byref(p));assert got==e['final_points']and score==e['score']and sum(got)==score,(i,q,got,e['final_points']);assert e['rating']==(score<6000)+(score<3000),(i,'source rating thresholds');assert bytes(p)==before,(i,'read-only scoring/RNG');assert lib.OregonArrivalPoints(C.byref(p),8)==0 and lib.OregonArrivalPoints(C.byref(p),255)==0
   assert e['packet'][909-900]==q['items'][0]+q['half_ox']and e['packet'][916-900]==q['health']//35
   old=[q['population']*(500-100*(q['health']//35)),50,q['items'][0]*4,sum(q['items'][3:6])*2,q['items'][1]*2,q['items'][2]//50,q['items'][6]//25,q['money']//100];old_display_mismatches+=old!=got;categories+=8;totals+=1;half+=q['half_ox']
  # Preserve the existing wide native API contract beyond original byte inputs.
  p=sample_party();p.items[:]=[65535]*7;expected=(5*300+50+65535*4+65535*3*2+65535*2+65535//50+65535//25+p.money//100)*p.occupation;assert lib.OregonArrivalScore(C.byref(p))==expected and expected>65535
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),original_semantic_phase_checks=len(f['original_proof']),source_rule_cases=totals,exact_category_values=categories,base_category_values=categories,source_display_quantities=categories,half_ox_cases=half,occupation_multipliers=[1,2,3],health_classes=[0,1,2,3],all_totals_match_original=True,source_rating_thresholds_match=True,sum_displayed_categories_matches_total=True,party_inventory_rng_unchanged=True,previous_page_mismatching_cases=old_display_mismatches,wide_native_score_preserved=True,scope='Production C source quantities, base/final category points and totals versus unmodified END/WIN instructions on stored numeric boundaries. Includes serializer rounding and occupation redistribution. Does not establish every gameplay branch or WIN layout/interaction/timing parity.')
 (ROOT/'tests/results/score_rules_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
