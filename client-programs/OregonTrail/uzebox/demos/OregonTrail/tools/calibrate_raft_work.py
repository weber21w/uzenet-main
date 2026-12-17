#!/usr/bin/env python3
"""Optional calibration of source BASIC overhead; never a per-tick period list.

The coefficient payload is generated once. Normal builds don't need NumPy,
firmware or capture snapshots. Native graphics clocks are not fitted.
"""
import gzip,hashlib,json
from pathlib import Path
import numpy as np
from pack_raft_clock_weights import pack_one
from raft_work_features import FEATURES,PHASES,features,phase_targets
ROOT=Path(__file__).resolve().parents[1]
def main():
 path=ROOT/'tests/fixtures/raft_work_original.json.gz';data=json.loads(gzip.decompress(path.read_bytes()));cases=[e for e in data['cases'] if e['terminal_line']==1170]
 rng=np.random.RandomState(1985);holdout=rng.rand(len(cases))<.25;ds=[features(e) for e in cases];y=np.array([phase_targets(e) for e in cases]);coefs=[];phase_reports=[]
 for k,names in enumerate(PHASES):
  x=np.array([[d[n] for n in names] for d in ds],dtype=float);weights=np.linalg.lstsq(x[~holdout],y[~holdout,k],rcond=1e-9)[0];weights=np.rint(weights).astype(int);coefs.append(weights.tolist());residual=(x@weights-y[:,k])/17030
  phase_reports.append(dict(phase=k,terms=list(zip(names,weights.tolist())),training_max_error_fields=float(np.max(np.abs(residual[~holdout]))),holdout_max_error_fields=float(np.max(np.abs(residual[holdout])))))
 def estimate(e):
  d=features(e);pieces=[sum(d[n]*w for n,w in zip(names,weights)) for names,weights in zip(PHASES,coefs)];pieces[3]+=e['graphics_cycles'];return np.cumsum(pieces)
 def expected(e):
  p=e['line_phase_cycles'];return np.array([p['1090'],p['1115'],p['1140'],e['cycles_to_1170']])
 err=np.array([(estimate(e)-expected(e))/17030 for e in cases]);continuous=[]
 for s in data['continuous']:
  errors=np.array([(estimate(e)-expected(e))/17030 for e in s['entries']]);continuous.append(dict(capture=s['capture'],bodies=len(errors),max_phase_errors_fields=np.max(abs(errors),axis=0).tolist(),max_body_error_fields=float(np.max(abs(errors[:,3]))),accumulated_body_error_fields=float(np.sum(errors[:,3]))))
 terminal={}
 for line in (900,950):
  values=[e['cycles_to_1170']-e['line_phase_cycles']['1115'] for e in data['cases'] if e['terminal_line']==line];terminal[line]=round(float(np.mean(values))) if values else 0
  print('Terminal decision',line,'cases',len(values),'range',min(values) if values else None,max(values) if values else None)
 lines=['/* Calibrated BASIC work costs, not exact source clocks. See manifest. */','typedef struct __attribute__((packed)){int32_t weight;uint8_t feature;} RaftWorkTerm;']
 for k,(names,weights) in enumerate(zip(PHASES,coefs)):
  lines.append(f'static const RaftWorkTerm raft_work_terms_{k}[] PROGMEM={{'+','.join('{'+str(w)+','+str(FEATURES.index(n))+'}' for n,w in zip(names,weights))+'};')
 lines+=['#define RAFT_WORK_LANDED_CYCLES '+str(terminal[900])+'UL','#define RAFT_WORK_MISSED_CYCLES '+str(terminal[950])+'UL']
 out=ROOT/'data/generated/raft/work_coefficients.inc';out.write_text('\n'.join(lines)+'\n');pack_one(out)
 report=dict(status='CALIBRATED_APPROXIMATION',source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),feature_source_sha256=hashlib.sha256((ROOT/'tools/raft_work_features.py').read_bytes()).hexdigest(),feature_names=FEATURES,coefficients=coefs,phase_reports=phase_reports,training_cases=int(sum(~holdout)),heldout_cases=int(sum(holdout)),heldout_max_phase_errors_fields=np.max(abs(err[holdout]),axis=0).tolist(),continuous=continuous,terminal_decision_cycles=terminal,scope='BASIC overhead estimated from live source work paths; graphics clocks separately exact. Numeric overhead residuals remain. No runtime sequence indexed by replay tick or seed.')
 (ROOT/'data/generated/raft/work_calibration.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('coefficients','feature_names','phase_reports')},indent=2))
if __name__=='__main__':main()
