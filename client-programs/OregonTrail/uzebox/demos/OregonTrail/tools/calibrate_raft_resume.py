#!/usr/bin/env python3
"""Optional calibration of live collision resume work, never a tick sequence."""
import gzip,hashlib,json
import numpy as np
from pack_raft_clock_weights import pack_one
from pathlib import Path
from raft_resume_features import FEATURES,PHASES,features,targets
ROOT=Path(__file__).resolve().parents[1]
def main():
 path=ROOT/'tests/fixtures/raft_resume_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));ds=[features(e) for e in f['cases']];y=np.array([targets(e) for e in f['cases']]);holdout=np.random.RandomState(770).rand(len(ds))<.25;weights=[];reports=[]
 for i,names in enumerate(PHASES):
  x=np.array([[d[n] for n in names] for d in ds],dtype=float);w=np.rint(np.linalg.lstsq(x[~holdout],y[~holdout,i],rcond=1e-9)[0]).astype(int);weights.append(w.tolist());err=(x@w-y[:,i])/17030
  reports.append(dict(phase=i,features=names,weights=w.tolist(),training_max_error_fields=float(max(abs(err[~holdout]))),heldout_max_error_fields=float(max(abs(err[holdout])))))
 original=[]
 for e in f['original']:
  d=features(e);p=[sum(d[n]*w for n,w in zip(names,ws)) for names,ws in zip(PHASES,weights)];p[2]+=e['graphics_cycles'];errors=(np.cumsum(p)-e['phase_cycles'])/17030;original.append(dict(capture=e['capture'],tick=e['tick'],phase_errors_fields=errors.tolist()))
 lines=['/* Calibrated loss-resume overhead, not exact BASIC/heap timing. */','typedef struct __attribute__((packed)){int32_t weight;uint8_t feature;} RaftResumeTerm;']
 for i,(names,ws) in enumerate(zip(PHASES,weights)):lines.append(f'static const RaftResumeTerm raft_resume_terms_{i}[] PROGMEM={{'+','.join('{'+str(w)+','+str(FEATURES.index(n))+'}' for n,w in zip(names,ws))+'};')
 (ROOT/'data/generated/raft/resume_coefficients.inc').write_text('\n'.join(lines)+'\n');pack_one(ROOT/'data/generated/raft/resume_coefficients.inc')
 report=dict(status='CALIBRATED_APPROXIMATION',source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),features_sha256=hashlib.sha256((ROOT/'tools/raft_resume_features.py').read_bytes()).hexdigest(),training_cases=int(sum(~holdout)),heldout_cases=int(sum(holdout)),phases=reports,original=original,scope='Accepted input to restored scene, original population/name loop, rock removal, box reset and next1070; graphics removal clocks excluded from fit and counted natively. Heap/GC and per-field presentation equivalence remain open.')
 (ROOT/'data/generated/raft/resume_calibration.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
