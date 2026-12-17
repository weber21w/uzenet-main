#!/usr/bin/env python3
"""Check portable LC RNG against original 6502 seed and range executions."""
import ctypes as C,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 source=json.loads((ROOT/'tests/fixtures/hunt_random_original.json').read_text());S=C.c_uint8*6;B=C.c_uint8*5
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'hunt.so';subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'hunt_random.c'),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.OregonHuntRandomSeed.argtypes=[C.POINTER(C.c_uint8),C.POINTER(C.c_uint8),C.c_uint16]
  lib.OregonHuntRandomRange.argtypes=[C.POINTER(C.c_uint8),C.c_uint16];lib.OregonHuntRandomRange.restype=C.c_uint16
  for case in source['seeds']:
   state=S();lib.OregonHuntRandomSeed(state,B.from_buffer_copy(bytes.fromhex(case['basic'])),case['timer']);assert bytes(state).hex()==case['state'],case
  for case in source['cases']:
   state=S.from_buffer_copy(bytes.fromhex(case['before']));result=lib.OregonHuntRandomRange(state,case['limit'])
   assert (result,bytes(state).hex())==(case['result'],case['after']),case
  # One seed, then every real original gameplay draw continuously, including
  # scenery generation before the first engine tick. No per-call injection.
  game_calls=0
  for filename in ('hunt_original.json','hunt_armed_original.json'):
   game=json.loads((ROOT/'tests/fixtures'/filename).read_text());seed=game['seed'];state=S()
   lib.OregonHuntRandomSeed(state,B.from_buffer_copy(bytes.fromhex(seed['basic'])),seed['timer'])
   assert bytes(state).hex()==seed['state']
   for case in game['range_calls']:
    assert bytes(state).hex()==case['before']
    value=lib.OregonHuntRandomRange(state,case['limit'])
    assert (value,bytes(state).hex())==(case['result'],case['after']),case
    game_calls+=1
 report={'status':'PASS','original_lc_sha256':source['source_sha256'],'seed_cases':len(source['seeds']),'range_calls':len(source['cases']),'continuous_original_gameplay_calls':game_calls,
  'scope':source['scope'],'linked_to_release':True}
 (ROOT/'tests/results/hunt_random_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
