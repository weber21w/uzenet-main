#!/usr/bin/env python3
"""The actual daily fatigue path versus original parsed-literal arithmetic."""
import ctypes as C,gzip,hashlib,json
from party_wire import Party,sample_party
from applesoft_float import encode
from verify_river_branches import ROOT,river_library

def main():
 path=ROOT/'tests/fixtures/fatigue_literal_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));changed=0
 with river_library()as lib:
  ptr=C.POINTER(Party);lib.OregonDailyEnsure.argtypes=[ptr];lib.OregonDailyApply.argtypes=[ptr,C.c_uint8,C.c_uint8];lib.OregonNumberOperation.argtypes=[C.POINTER(C.c_uint8)]*3+[C.c_uint8];T=C.c_uint8*5
  for case in f['cases']:
   p=sample_party();p.weather_ready=1;p.weather=p.temperature=p.precip=0;lib.OregonDailyEnsure(C.byref(p));p.simulation[3][:]=bytes.fromhex(case['before']);rng=bytes(p.random_state);lib.OregonDailyApply(C.byref(p),1,0);assert bytes(p.simulation[3]).hex()==case['after'],case;assert bytes(p.random_state)==rng
   old=T();lib.OregonNumberOperation(old,T.from_buffer_copy(bytes.fromhex(case['before'])),T.from_buffer_copy(encode(.8)),0);changed+=bytes(old).hex()!=case['after']
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),original_literal_cases=len(f['cases']),previous_rounded_literal_mismatches=changed,production_daily_path=True,rng_unchanged=True,scope=f['scope'])
 (ROOT/'tests/results/fatigue_literal_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
