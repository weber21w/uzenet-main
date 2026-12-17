#!/usr/bin/env python3
"""Report the current runtime cadence gap against original work-clock evidence."""
import gzip,json,re,statistics
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 fixture=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_timing_original.json.gz').read_bytes()))
 fixed=int(re.search(r'OREGON_RAFT_TICK_FIELDS\s+(\d+)u',(ROOT/'raft_clock.h').read_text())[1]);reports=[]
 for s in fixture['scenarios']:
  assert not s['core_modified'];values=[]
  for e in s['entries']:
   assert e['after']['scalars']['TC']==e['before']['scalars']['TC']+1
   assert 0<e['line_phase_cycles']['1090']<e['cycles_to_1170']
   values.append(e['cycles_to_1170']/17030)
  reports.append({'capture':s['capture'],'bodies':len(values),'original_body_fields':{'minimum':min(values),'median':statistics.median(values),'maximum':max(values)},'fixed_runtime_fields':fixed,'all_bodies_differ_from_fixed_period':all(abs(v-fixed)>1 for v in values)})
 report={'status':'MEASURED','runtime_cadence_matches_original':False,'scenarios':reports,'scope':fixture['scope']}
 (ROOT/'tests/results/raft_timing_gap.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
