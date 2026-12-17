#!/usr/bin/env python3
"""Optional live960 BASIC clock fit, separate from exact DALLES call clocks."""
import gzip,hashlib,json
from probe_raft_interpreter import ROOT
FEATURES=('base','vars','first','first_vars','new','new_text','new_h1','tail','pzero','pone','yneg')
def rows(f):
 for i,e in enumerate(f['cases']):
  arrays=e['before']['arrays'];v=e['variables'];previous=0
  for step,s in enumerate(e['steps']):
   p=e['start_position']+step;first=step==0;new=step==1
   d=dict(base=1,vars=v,first=int(first),first_vars=v*first,new=int(new),new_text=int(new and 'T$'in arrays),new_h1=int(new and 'H1'in arrays),tail=0,pzero=int(p==0),pone=int(p==1),yneg=int(p<2))
   yield i,d,s['start']-previous;previous=s['end']
  new=len(e['steps'])==1;d=dict.fromkeys(FEATURES,0);d.update(base=1,vars=v,new=int(new),new_text=int(new and 'T$'in arrays),new_h1=int(new and 'H1'in arrays),tail=1)
  yield i,d,e['terminal_cycles']-previous

def main():
 import numpy as np
 path=ROOT/'tests/fixtures/raft_glide_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));data=list(rows(f));x=np.array([[d[n]for n in FEATURES]for _,d,_ in data],float);y=np.array([t for _,_,t in data]);hold=np.array([i==0 or f['cases'][i]['tick']==175 or f['cases'][i]['start_position']in(3,9,13)for i,_,_ in data]);w=np.rint(np.linalg.lstsq(x[~hold],y[~hold],rcond=1e-9)[0]).astype(int);err=x@w-y
 cumulative=[];total=0;last=-1
 for (i,_,_),e in zip(data,err):
  if i!=last:total=0;last=i
  total+=e;cumulative.append(total)
 d=dict(zip(FEATURES,map(int,w)));assert d['first_vars']==-d['vars'];assert all(-32768<=d[n]<=65535 for n in FEATURES)
 lines=['/* Calibrated original960 BASIC work only; no movie/position-indexed table. */']
 for name,value in d.items():lines.append('#define RAFT_GLIDE_WEIGHT_'+name.upper()+' '+str(value))
 (ROOT/'data/generated/raft/glide_coefficients.inc').write_text('\n'.join(lines)+'\n')
 report=dict(status='CALIBRATED_APPROXIMATION',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),features=FEATURES,weights=d,source_work_phases=len(data),heldout_work_phases=int(sum(hold)),max_phase_error_cycles=float(max(abs(err))),heldout_max_phase_error_cycles=float(max(abs(err[hold]))),max_cumulative_error_fields=float(max(abs(np.array(cumulative)))/17030),scope='Live dictionary count, first/new-B/tail phase, allocated H1/T$ arrays and signed coordinate branches. Complete source sequences/positions are held out together. Exact numeric graphics work is added independently; no recorded tick periods or position table.')
 (ROOT/'data/generated/raft/glide_calibration.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
