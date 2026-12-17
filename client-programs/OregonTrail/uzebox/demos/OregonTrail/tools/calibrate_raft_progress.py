#!/usr/bin/env python3
"""Calibrate source drawing checkpoints with live source/native features."""
import ctypes as C,gzip,hashlib,json
import numpy as np
from pack_raft_clock_weights import pack_one
from raft_dialog_render_host import ROOT,dialog_renderer,party_loss,Trace
from raft_progress_features import FEATURES,HEIGHT,ADVANCE,TextFeatures
def main():
 path=ROOT/'tests/fixtures/raft_progress_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));pf=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_dialog_pixels_original.json.gz').read_bytes()));before={(e['capture'],e['tick']):bytes.fromhex(e['before_hgr']) for e in pf['cases']};rows=[];border=[[]for _ in range(16)];footer=[];original=[]
 with dialog_renderer() as lib:
  ts=(Trace*64).in_dll(lib,'dialog_trace')
  for i,e in enumerate(f['cases']):
   raw=before[e['capture'],e.get('tick',e.get('checkpoint_tick'))];p,l,k=party_loss(e['before']);lib.TestDialogTrace((C.c_uint8*7680).from_buffer_copy(raw),C.byref(p),k,C.byref(l));n=C.c_uint16.in_dll(lib,'dialog_trace_count').value;assert n==len(e['events']),(i,n,len(e['events']))
   v=e['variables'];z=int(e['before']['scalars']['Z']);feat=TextFeatures(v,z);b=[1,v,z,v*z,z*z];frame_end=e['events'][15]['end'];entry=[]
   for j,(t,target) in enumerate(zip(ts[:n],e['events'])):
    if 'hgr'in target:assert bytes(t.hgr).hex()==target['hgr'],(i,j,'original pixels')
    if 'hgr_sha256'in target:assert hashlib.sha256(bytes(t.hgr)).hexdigest()==target['hgr_sha256'],(i,j,'source pixels')
    td={name:getattr(t,name)for name in ('kind','index','logical','consumed','total','y','records')};td['text']=t.text.decode()
    if t.kind<3:border[j].append((b,target['start'],target['end'],e['original'],i))
    elif t.kind==3:
     values=feat.add(td);rows.append((values,target['end']-frame_end,e['original'],i));entry.append(dict(features=values,target=target['end']-frame_end))
    elif t.kind==4:footer.append((b+[int(z>0)],target['end']-e['events'][j-1]['end'],e['original'],i))
   if e['original']:original.append(dict(capture=e['capture'],tick=e['tick'],text=entry))
   if (i+1)%512==0:print('Native/source stages',i+1,flush=True)
 # Fixture order: original14 followed by mutations. Hold out complete source
 # cases so all stages of a held-out dialog remain outside fitting.
 held=np.random.RandomState(810).rand(len(f['cases']))<.25
 def fit(data,scale=256):
  x=np.array([r[0]for r in data],float);y=np.array([r[1]for r in data]);test=np.array([r[2] or held[r[3]]for r in data]);w=np.rint(np.linalg.lstsq(x[~test],y[~test],rcond=1e-8)[0]*scale).astype(int);err=((x@w+scale//2)//scale-y)/17030
  return w,dict(training_max_error_fields=float(max(abs(err[~test]))),heldout_max_error_fields=float(max(abs(err[test]))))
 bw=[];br=[]
 for data in border:
  w,r=fit([(x,end,orig,i)for x,start,end,orig,i in data]);bw.append(w.tolist());br.append(r)
 tw,tr=fit(rows);fw,fr=fit(footer)
 sw,sr=fit([(x,start,orig,i)for x,start,end,orig,i in border[0]])
 report=dict(status='CALIBRATED_APPROXIMATION',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),features=FEATURES,scale=256,border_weights=bw,clear_start_weights=sw.tolist(),text_weights=tw.tolist(),footer_weights=fw.tolist(),border_reports=br,clear_start_report=sr,text_report=tr,footer_report=fr,cases=len(f['cases']),original=original,scope='Live operation timing from original instruction oracle, independently checked visible stages on input-only captures. Geometry and event sequence compared against production C. Full per-field drawing and arbitrary heap GC remain unproven.')
 (ROOT/'data/generated/raft/progress_calibration.json').write_text(json.dumps(report,indent=2)+'\n')
 lines=['/* Calibrated source drawing checkpoints; no replay-indexed values. */','static const int32_t raft_progress_border[16][5] PROGMEM={'+','.join('{'+','.join(map(str,w))+'}'for w in bw)+'};','static const int32_t raft_progress_clear_start[5] PROGMEM={'+','.join(map(str,sw))+'};','static const int32_t raft_progress_text[] PROGMEM={'+','.join(map(str,tw))+'};','static const int32_t raft_progress_footer[] PROGMEM={'+','.join(map(str,fw))+'};','static const uint8_t raft_progress_height[96] PROGMEM={'+','.join(map(str,HEIGHT))+'};']
 (ROOT/'data/generated/raft/progress_coefficients.inc').write_text('\n'.join(lines)+'\n');pack_one(ROOT/'data/generated/raft/progress_coefficients.inc');print(json.dumps({k:v for k,v in report.items()if k not in ('original','border_weights','text_weights','footer_weights','features')},indent=2))
if __name__=='__main__':main()
