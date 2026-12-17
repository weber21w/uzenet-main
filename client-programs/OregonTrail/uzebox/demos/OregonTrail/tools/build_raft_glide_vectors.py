#!/usr/bin/env python3
"""Original960 matrices: full pixels/DPB and BASIC/graphics timing components."""
import csv,gzip,hashlib,json,zipfile
from analyze_reference_tas import variables
from applesoft_float import encode
from build_raft_resume_vectors import tables
from raft_glide_oracle import ROOT,glide_clock

def hgr(raw):return bytes(raw[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x]for y in range(192)for x in range(40))
def without_arrays(raw,names):
 b=bytearray(raw);p=int.from_bytes(b[0x6b:0x6d],'little');end=int.from_bytes(b[0x6d:0x6f],'little')
 while p<end:
  a,c=b[p:p+2];name=chr(a&127)+(chr(c&127)if c&127 else '')+('$'if c&128 else '');length=int.from_bytes(b[p+2:p+4],'little')
  if name in names:b[p:end-length]=b[p+length:end];end-=length
  else:p+=length
 b[0x6d:0x6f]=end.to_bytes(2,'little');return b

def main():
 entries=[];provenance=[]
 with glide_clock()as run:
  folder=ROOT/'tests/build/tas-replay/raft-progress-stationary81';m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified'];rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'));row=next(r for r in rows if r['tick']=='226' and r['line']=='960')
  for name in ('snapshots.zip','raft.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==m['capture_files'][name]
  with zipfile.ZipFile(folder/'snapshots.zip')as z:
   raw=z.read('raft/0226_960.bin');target=raw;card=z.read('raft_resume/0226_accepted_lc.bin');out,total=run(raw,card,row);end=next(r for r in rows if r['tick']=='226' and r['line']=='900');assert total==int(end['cycles'])-int(row['cycles']);expected=z.read('raft/0226_900.bin');assert variables(out)==variables(expected) and hgr(out)==hgr(expected) and out[0x3a85:0x3ab5]==expected[0x3a85:0x3ab5]
   for i,s in enumerate(run.steps):assert s['hgr']==hgr(z.read(f'glide/{i+1:04}.bin')).hex()
   _,_,count=tables(raw);entries.append(dict(original=True,capture=folder.name,tick=226,start_position=16,variables=count,before=variables(raw),before_dpb=raw[0x3a85:0x3ab5].hex(),before_hgr_sha256=hashlib.sha256(hgr(raw)).hexdigest(),steps=run.steps,terminal_cycles=total,after=variables(out),render_capture='raft-stationary-glide',render_tick=225,mutations=[]))
  provenance.append(dict(capture=folder.name,capture_files=m['capture_files'],core_modified=False))
  for capture,ticks,render_capture in (('raft-resume-stationary74',(1,60,180,225),'raft-stationary-glide'),('raft-resume74',(1,15,80,175,200),'raft-drift-exact-clock')):
   folder=ROOT/'tests/build/tas-replay'/capture;m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified']
   for name in ('snapshots.zip','raft.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==m['capture_files'][name]
   rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'))
   with zipfile.ZipFile(folder/'snapshots.zip')as z:
    for tick in ticks:
     raw=z.read(f'raft/{tick:04}_1170.bin');card=z.read(f'raft_lc/{tick:04}_1170.bin');r=dict(next(r for r in rows if int(r['tick'])==tick and r['line']=='1170'));r.update(pc=0xd805)
     for remove in ((),('T$',),('H1',),('T$','H1')):
      if remove and not all(n in tables(raw)[1]for n in remove):continue
      for position in range(18):
       b=without_arrays(raw,remove);b[0xb8:0xba]=target[0xb8:0xba];b[0x75:0x77]=target[0x75:0x77];sc,ar,count=tables(b);assert 'B'not in sc;b[sc['HP']:sc['HP']+5]=encode(position)
       out,total=run(b,card,r);a=variables(out);v=variables(b);assert a['random_state']==v['random_state'] and a['arrays']['I']==v['arrays']['I'] and a['scalars']['TC']==v['scalars']['TC'];steps=[]
       for s in run.steps:steps.append({**{k:v for k,v in s.items()if k!='hgr'},'hgr_sha256':hashlib.sha256(bytes.fromhex(s['hgr'])).hexdigest()})
       assert len(steps)==18-position and a['scalars']['HP']==17
       entries.append(dict(original=False,capture=capture,tick=tick,start_position=position,variables=count,before=v,before_dpb=b[0x3a85:0x3ab5].hex(),before_hgr_sha256=hashlib.sha256(hgr(b)).hexdigest(),steps=steps,terminal_cycles=total,after=a,render_capture=render_capture,render_tick=tick,mutations=['1170 control pointer to existing960','HP']+(['remove arrays '+','.join(remove)]if remove else [])))
     print('glide source donor',capture,tick,flush=True)
   provenance.append(dict(capture=capture,capture_files=m['capture_files'],core_modified=False))
 data=dict(cases=entries,provenance=provenance,oracle=run.provenance,scope='One independently matched original960->900 and labeled boundary sequences varying HP0..17 and nine prior dictionaries/DPB histories. Every instruction/HGR access runs unchanged. Synthetic redirects are not new complete games; loading after900 is excluded.')
 path=ROOT/'tests/fixtures/raft_glide_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print(path,len(entries),path.stat().st_size)
if __name__=='__main__':main()
