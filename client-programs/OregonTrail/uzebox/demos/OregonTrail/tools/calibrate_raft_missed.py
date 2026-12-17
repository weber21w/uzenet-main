#!/usr/bin/env python3
"""Optional calibrated950 work using observed native arithmetic, no tick lookup."""
import ctypes as C,gzip,hashlib,json
import numpy as np
from raft_loss_host import ROOT,loss_library,party,Work
from verify_party_raft import Loss
from raft_loss_features import features,FEATURES
NAMES=('base','vars','first','text','records','singular','digits','labels','bound_bits','loss_bits','random_calls','random_exponents','random_zeros','random_ones','before_ones','product_exponents','zero_items','singular_special','first_items','selected_mask_bits')
def main():
 path=ROOT/'tests/fixtures/raft_missed_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));rows=[]
 with loss_library()as lib:
  for e in f['cases']:
   p=party(e);l=Loss();w=Work();lib.OregonRaftApplyLossWork(C.byref(p),2,C.byref(l),C.byref(w));assert list(p.items)==e['after']['arrays']['I']['values'][2:9] and bytes(p.random_state).hex()==e['after']['random_state'];rows.append(features(e,w))
 x=np.array([[d[n]for n in NAMES]for d in rows]);y=np.array([e['roll_cycles']-(10835 if d['records'] else 0)for e,d in zip(f['cases'],rows)]);hold=np.random.RandomState(950).rand(len(rows))<.25;hold[0]=True
 w=np.rint(np.linalg.lstsq(x[~hold],y[~hold],rcond=1e-9)[0]).astype(int);err=(x@w-y)/17030
 assert all(-32768<=int(v)<=32767 for v in w)
 lines=['/* Original950 preparation to virtual750 (or960 for no losses). */','static const RaftLossTerm raft_missed_terms[] PROGMEM={'+','.join('{'+str(v)+','+str(FEATURES.index(n))+'}'for n,v in zip(NAMES,w)if v)+'};']
 (ROOT/'data/generated/raft/missed_coefficients.inc').write_text('\n'.join(lines)+'\n')
 report=dict(status='CALIBRATED_APPROXIMATION',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),features=NAMES,weights=w.tolist(),virtual_gui_preamble=10835,gui_header_correction=13664,training_cases=int(sum(~hold)),heldout_cases=int(sum(hold)),max_error_fields=float(max(abs(err))),heldout_max_error_fields=float(max(abs(err[hold]))),original_error_fields=float(err[0]),scope='Live RNG/FAC and inventory work, measured original950->800/960. For nonempty losses the shared750 GUI preamble is subtracted so existing drawing/input clocks can be reused. No replay-indexed periods; arbitrary heap GC remains open.')
 (ROOT/'data/generated/raft/missed_calibration.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
