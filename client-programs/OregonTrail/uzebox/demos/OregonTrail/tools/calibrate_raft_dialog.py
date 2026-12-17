#!/usr/bin/env python3
"""Optional calibration of source750 to SPACE-ready; live text only."""
import gzip,hashlib,json
import numpy as np
from raft_dialog_features import ROOT,FEATURES,ADVANCE,features
def main():
 path=ROOT/'tests/fixtures/raft_dialog_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));es=f['cases']+f['original'];n=len(f['cases'])
 x=np.array([features(e) for e in es],dtype=float);y=np.array([e['phase_cycles'][-1] for e in es]);hold=np.random.RandomState(800).rand(n)<.25
 fitted=np.linalg.lstsq(x[:n][~hold],y[:n][~hold],rcond=1e-8)[0];weights=np.rint(fitted*np.r_[np.full(10,256),np.ones(96*7)]).astype(int)
 assert max(abs(weights[10:]))<32768
 errors=((x[:,:10]@weights[:10]+128)//256+x[:,10:]@weights[10:]-y)/17030
 active=[c for c in range(96) if any(weights[10+7*c:17+7*c])];mapping=[active.index(c)+1 if c in active else 0 for c in range(96)]
 lines=['/* Calibrated live dialog text, not exact BASIC/heap execution. */','static const int32_t raft_dialog_base[10] PROGMEM={'+','.join(map(str,weights[:10]))+'};','static const uint8_t raft_dialog_advance[96] PROGMEM={'+','.join(map(str,ADVANCE))+'};','static const uint8_t raft_dialog_character_map[96] PROGMEM={'+','.join(map(str,mapping))+'};',f'static const int16_t raft_dialog_character[{len(active)+1}][7] PROGMEM={{','{0,0,0,0,0,0,0},']
 lines+=['{'+','.join(map(str,weights[10+7*c:17+7*c]))+'},' for c in active];lines+=['};']
 (ROOT/'data/generated/raft/dialog_coefficients.inc').write_text('\n'.join(lines)+'\n')
 report=dict(status='CALIBRATED_APPROXIMATION',source_fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),features_sha256=hashlib.sha256((ROOT/'tools/raft_dialog_features.py').read_bytes()).hexdigest(),features=FEATURES,base_weight_scale=256,weights=weights.tolist(),training_cases=int(sum(~hold)),heldout_cases=int(sum(hold)),training_max_error_fields=float(max(abs(errors[:n][~hold]))),heldout_max_error_fields=float(max(abs(errors[:n][hold]))),original_max_error_fields=float(max(abs(errors[n:]))),original_errors_fields=errors[n:].tolist(),scope='Collision750 to first SPACE keyboard poll, based on live header, loss strings, source scalar count and glyph horizontal phases. Synthetic text/quantity boundaries held out before fitting. Arbitrary string-heap GC and progressive presentation remain open.')
 (ROOT/'data/generated/raft/dialog_calibration.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ('features','weights')},indent=2))
if __name__=='__main__':main()
