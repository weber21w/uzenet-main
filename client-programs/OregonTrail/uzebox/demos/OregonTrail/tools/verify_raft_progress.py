#!/usr/bin/env python3
"""Execute production progression timing and pixels against original stages."""
import argparse,ctypes as C,gzip,hashlib,json,csv,zipfile
from raft_dialog_render_host import ROOT,dialog_renderer,party_loss,Trace
from raft_progress_features import TextFeatures
class Time(C.Structure):
 _pack_=1
 _fields_=[('glyph_cycles',C.c_int32),('last',C.c_uint32),('previous_chars',C.c_uint16)]+[(n,C.c_uint8)for n in ('variables','records','lines','logical','total','wrapped')]
class Step(C.Structure):_fields_=[('text',C.c_char_p)]+[(n,C.c_uint8)for n in ('kind','index','logical','consumed','total','y','records')]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--verify-captures',action='store_true');args=ap.parse_args()
 path=ROOT/'tests/fixtures/raft_progress_original.json.gz';f=json.loads(gzip.decompress(path.read_bytes()));cal=json.loads((ROOT/'data/generated/raft/progress_calibration.json').read_text());assert hashlib.sha256(path.read_bytes()).hexdigest()==cal['fixture_sha256']
 pf=json.loads(gzip.decompress((ROOT/'tests/fixtures/raft_dialog_pixels_original.json.gz').read_bytes()));before={(e['capture'],e['tick']):bytes.fromhex(e['before_hgr'])for e in pf['cases']};n_stages=0;max_error=0;independent=0;orig=[]
 def predict(w,x):return (sum(a*b for a,b in zip(w,x))+128)//256
 with dialog_renderer(('raft_progress_time.c',)) as lib:
  lib.OregonRaftProgressReset.argtypes=[C.POINTER(Time),C.c_uint8,C.c_uint8];lib.OregonRaftProgressEstimate.argtypes=[C.POINTER(Time),C.POINTER(Step)];lib.OregonRaftProgressEstimate.restype=C.c_uint32
  ts=(Trace*64).in_dll(lib,'dialog_trace')
  for e in f['cases']:
   raw=before[e['capture'],e.get('tick',e.get('checkpoint_tick'))];p,l,k=party_loss(e['before']);lib.TestDialogTrace((C.c_uint8*7680).from_buffer_copy(raw),C.byref(p),k,C.byref(l));count=C.c_uint16.in_dll(lib,'dialog_trace_count').value;assert count==len(e['events'])
   v=e['variables'];z=int(e['before']['scalars']['Z']);b=[1,v,z,v*z,z*z];time=Time();lib.OregonRaftProgressReset(C.byref(time),v,z);feat=TextFeatures(v,z);previous=0;items=[]
   for i,(t,want) in enumerate(zip(ts[:count],e['events'])):
    if 'hgr'in want:assert bytes(t.hgr).hex()==want['hgr']
    if 'hgr_sha256'in want:assert hashlib.sha256(bytes(t.hgr)).hexdigest()==want['hgr_sha256']
    step=Step(t.text,*[getattr(t,n)for n in ('kind','index','logical','consumed','total','y','records')]);got=lib.OregonRaftProgressEstimate(C.byref(time),C.byref(step))
    if t.kind<3:expected=predict(cal['border_weights'][i],b)
    elif t.kind==3:
     td={n:getattr(t,n)for n in ('logical','total','consumed','y')};td['text']=t.text.decode();expected=predict(cal['border_weights'][15],b)+predict(cal['text_weights'],feat.add(td))
    elif t.kind==4:expected=previous+predict(cal['footer_weights'],b+[int(z>0)])
    else:continue # Final ready gate remains independently checked by Pass79.
    assert expected==got,(e.get('tick'),i,'production estimate',expected,got)
    err=abs(got-want['end'])/17030;max_error=max(max_error,err);assert err<.2,(e.get('tick'),i,err)
    assert got>=previous;previous=got;n_stages+=1;items.append(dict(kind=t.kind,index=t.index,source_end=want['end'],native_end=got,hgr_sha256=hashlib.sha256(bytes(t.hgr)).hexdigest()))
   if e['original'] and args.verify_captures:
    cap='raft-progress-stationary81' if 'stationary'in e['capture'] else 'raft-progress81';folder=ROOT/'tests/build/tas-replay'/cap;m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified'] and m['raft_progress_trace']
    for name in ('snapshots.zip','raft.tsv','raft_detail.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==m['capture_files'][name]
    tick=e['tick'];row=next(r for r in csv.DictReader((folder/'raft.tsv').open(),delimiter='\t') if int(r['tick'])==tick and r['line']=='750');events=[r for r in csv.DictReader((folder/'raft_detail.tsv').open(),delimiter='\t') if int(r['tick'])==tick and r['kind'].startswith('progress:')];assert len(events)==len(e['events'])
    with zipfile.ZipFile(folder/'snapshots.zip') as zs:
     for i,(a,r)in enumerate(zip(e['events'],events)):
      assert a['end']==int(r['cycles'])-int(row['cycles']) and a['hgr']==zs.read(f'raft_progress/{tick:04}_{i+1:02}.hgr').hex()
    independent+=len(events);orig.append(dict(capture=cap,tick=tick,stages=items))
 report=dict(status='PASS',fixture_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),dialogs=len(f['cases']),independently_checked_original_stages=independent,production_timed_stages=n_stages,max_estimator_error_fields=max_error,original=orig,scope='Production C intermediate framebuffer sequence and live work model; original stage cycles/images independently match unmodified Virtu. Stage timing is calibrated, not full per-field or scanline equivalence.')
 (ROOT/'tests/results/raft_progress_native.json').write_text(json.dumps(report,indent=2)+'\n')
 if args.verify_captures:(ROOT/'tests/results/raft_progress_capture_provenance.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps({k:v for k,v in report.items()if k!='original'},indent=2))
if __name__=='__main__':main()
