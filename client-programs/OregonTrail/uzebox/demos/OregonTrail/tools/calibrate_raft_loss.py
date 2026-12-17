#!/usr/bin/env python3
"""Optional live loss-roll calibration; no replay-indexed clock table."""
import ctypes as C,gzip,hashlib,json
import numpy as np
from pathlib import Path
from raft_loss_host import ROOT,loss_library,party,Work
from verify_party_raft import Loss
from raft_loss_features import FEATURES,features

def main():
 path=ROOT/'tests/fixtures/raft_loss_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));rows=[]
 with loss_library() as lib:
  for e in f['cases']+f['original']:
   p=party(e);w=Work();l=Loss();lib.OregonRaftApplyLossWork(C.byref(p),int(e['before']['scalars']['RO']!=-1),C.byref(l),C.byref(w))
   assert bytes(p.random_state).hex()==e['after']['random_state']
   assert list(p.items)==[int(v) for v in e['after']['arrays']['I']['values'][2:9]]
   assert w.random_calls==e['random_calls']
   rows.append(features(e,w))
 x=np.array([[d[n] for n in FEATURES] for d in rows],dtype=float);y=np.array([e['phase_cycles'][0] for e in f['cases']+f['original']]);n=len(f['cases']);hold=np.random.RandomState(740).rand(n)<.25;w=np.rint(np.linalg.lstsq(x[:n][~hold],y[:n][~hold],rcond=1e-9)[0]).astype(int);errors=(x@w-y)/17030
 assert all(-32768<=int(v)<=32767 for v in w)
 lines=['/* Calibrated original loss rolling, not exact BASIC/heap execution. */','typedef struct __attribute__((packed)){int16_t weight;uint8_t feature;} RaftLossTerm;','static const RaftLossTerm raft_loss_terms[] PROGMEM={'+','.join('{'+str(v)+','+str(i)+'}' for i,v in enumerate(w))+'};'];(ROOT/'data/generated/raft/loss_coefficients.inc').write_text('\n'.join(lines)+'\n')
 report=dict(status='CALIBRATED_APPROXIMATION',source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),feature_source_sha256=hashlib.sha256((ROOT/'tools/raft_loss_features.py').read_bytes()).hexdigest(),features=FEATURES,weights=w.tolist(),training_cases=int(sum(~hold)),heldout_cases=int(sum(hold)),training_max_error_fields=float(max(abs(errors[:n][~hold]))),heldout_max_error_fields=float(max(abs(errors[:n][hold]))),original_max_error_fields=float(max(abs(errors[n:]))),original_errors_fields=errors[n:].tolist(),scope='Loss rolling estimates based on actual native RNG/FAC observations and live party/loss results. Source phase ends before audio at740; arbitrary string-heap GC remains open.')
 (ROOT/'data/generated/raft/loss_calibration.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
