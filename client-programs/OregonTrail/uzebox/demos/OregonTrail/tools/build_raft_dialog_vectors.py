#!/usr/bin/env python3
"""Independently verify original dialog boundaries, then vary live loss text.

The randomized cases enter at source750. They are labeled boundary tests, not
new input-only playthroughs. No replay tick is an estimator input.
"""
import argparse,csv,gzip,hashlib,json,random,zipfile
from analyze_reference_tas import variables
from applesoft_float import encode
from build_raft_resume_vectors import tables
from raft_dialog_oracle import dialog_clock,ROOT

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--cases',type=int,default=2048);ap.add_argument('--pixels-output',action='store_true');ap.add_argument('--progress-output',action='store_true');args=ap.parse_args()
 gen=random.Random(0x750800);original=[];donors=[];matrix=[];provenance=[];pixels=[];progress=[]
 def pixel_case(before,after,b,**metadata):
  def hgr(raw):return bytes(raw[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40)).hex()
  if args.pixels_output:pixels.append(dict(before=b,before_hgr=hgr(before),after_hgr=hgr(after),**metadata))
 with dialog_clock() as run:
  for capture in ('raft-dialog79','raft-dialog-stationary79'):
   folder=ROOT/'tests/build/tas-replay'/capture;m=json.loads((folder/'replay_manifest.json').read_text())
   assert not m['core_modified'] and m['raft_dialog_trace']
   for name in ('snapshots.zip','raft.tsv','raft_resume.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==m['capture_files'][name]
   rows={int(r['tick']):r for r in csv.DictReader((folder/'raft.tsv').open(),delimiter='\t') if r['line']=='750'}
   with zipfile.ZipFile(folder/'snapshots.zip') as z:
    for end in csv.DictReader((folder/'raft_resume.tsv').open(),delimiter='\t'):
     if end['kind']!='ready' or int(end['tick']) not in rows:continue
     tick=int(end['tick']);row=rows[tick];raw=z.read(f'raft/{tick:04}_750.bin');lc=z.read(f'raft_lc/{tick:04}_1170.bin')
     expected=z.read(f'raft_resume/{tick:04}_ready.bin');out,ph=run(raw,lc,row)
     assert ph[-1]==int(end['cycles'])-int(row['cycles'])
     # Snapshot format lacks initial P flags. Only inactive PHP stack residue
     # can differ; compare every other low-RAM byte and all language-card RAM.
     differences=[i for i,(a,b) in enumerate(zip(out,expected)) if a!=b]
     assert all(0x100<=i<0x100+int(end['sp']) for i in differences),differences
     assert run.card==z.read(f'raft_resume/{tick:04}_ready_lc.bin')
     assert run.poll_pc==0x67f1 and run.key_clears==1
     for key in (160,141):
      _,kp=run(raw,lc,row,key);assert kp==ph and run.poll_key==key&127 and run.key_clears==1
     _,_,count=tables(raw);b=variables(raw)
     original.append(dict(capture=capture,tick=tick,before=b,variables=count,phase_cycles=ph,inactive_stack_differences=differences))
     if args.progress_output:progress.append(dict(before=b,variables=count,capture=capture,tick=tick,original=True,events=run.progress))
     pixel_case(raw,expected,b,capture=capture,tick=tick,original=True)
     donors.append((capture,tick,raw,lc,row))
   provenance.append(dict(capture=capture,movie_sha256=m['movie_sha256'],snapshots_sha256=m['capture_files']['snapshots.zip'],core_dll_sha256=m['core_dll_sha256'],core_modified=False))
  plural=('oxen','sets of clothing','bullets','wagon wheels','wagon axles','wagon tongues','pounds of food')
  singular=('ox','set of clothing','bullet','wagon wheel','wagon axle','wagon tongue','pound of food')
  for i in range(args.cases):
   capture,tick,raw,lc,row=gen.choice(donors);before=bytearray(raw);sc,ar,count=tables(before)
   top=int.from_bytes(before[0x6f:0x71],'little')-512
   assert top>int.from_bytes(before[0x6d:0x6f],'little')+128
   before[0x6f:0x71]=top.to_bytes(2,'little');cursor=top
   def string(p,s):
    nonlocal cursor
    b=s.encode();before[cursor:cursor+len(b)]=b;before[p:p+3]=bytes([len(b)])+cursor.to_bytes(2,'little');cursor+=len(b)
   destroyed=i%17==0;rock=bool(gen.randrange(2));records=[]
   for n in range(5):
    name=''.join(gen.choice("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 .-'") for _ in range(gen.randrange(1,10)))
    string(ar['N$']+3*n,name)
    if gen.random()<.22:records.append(name+' (drowned)')
   for n in range(7):
    if gen.random()<.55:
     value=gen.choice((1,2,3,9,10,11,99,100,999,1000,9999,65535))
     records.append(str(value)+' '+(singular[n] if value==1 else plural[n]))
   if destroyed or len(records)>9:destroyed=True;records=[]
   header='The raft is destroyed, everything has been lost.' if destroyed else ('The raft has hit a rock.' if rock else 'The raft has hit the shore.')
   string(sc['A$'],header);string(sc['Z$'],'  You have lost:' if records else '')
   before[sc['Z']:sc['Z']+5]=encode(len(records));before[sc['RO']:sc['RO']+5]=encode(0 if rock else -1)
   for n in range(11):string(ar['T$']+3*n,records[n] if n<len(records) else '')
   assert cursor<top+512
   out,ph=run(before,lc,row)
   assert variables(out)['random_state']==variables(before)['random_state'] and run.key_clears==1
   matrix.append(dict(capture=capture,checkpoint_tick=tick,before=variables(before),variables=count,phase_cycles=ph,mutations=['source750 strings/heap reservation','record count','collision header']))
   if args.progress_output:progress.append(dict(before=variables(before),variables=count,capture=capture,checkpoint_tick=tick,original=False,events=[dict({k:v for k,v in e.items() if k!='hgr'},hgr_sha256=hashlib.sha256(bytes.fromhex(e['hgr'])).hexdigest()) for e in run.progress]))
   pixel_case(before,out,variables(before),capture=capture,checkpoint_tick=tick,original=False)
   if (i+1)%512==0:print('Dialog source cases',i+1,flush=True)
 data=dict(original=original,cases=matrix,provenance=provenance,cpu=run.provenance,scope='Full original750 through first SPACE keyboard poll. Fourteen independent unmodified-emulator boundaries match cycles, active RAM and all language-card RAM; synthetic text boundaries retain source code. Arbitrary heap garbage collection and progressive pixels are not certified.')
 path=ROOT/'tests/fixtures/raft_dialog_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Dialog fixture',len(original),'unaltered paths,',len(matrix),'mutated boundaries,',path.stat().st_size,'bytes')
 if args.pixels_output:
  from raft_dialog_pixel_vectors import append_missed
  pixel_data=dict(original_count=len(original),cases=pixels,provenance=provenance);append_missed(pixel_data)
  p=ROOT/'tests/fixtures/raft_dialog_pixels.json.gz';p.write_bytes(gzip.compress(json.dumps(pixel_data,separators=(',',':')).encode(),mtime=0));print('Dialog pixel fixture',p.stat().st_size,'bytes')
  pixel_data['cases']=[e for e in pixel_data['cases'] if e['original']]
  p=ROOT/'tests/fixtures/raft_dialog_pixels_original.json.gz';p.write_bytes(gzip.compress(json.dumps(pixel_data,separators=(',',':')).encode(),mtime=0))
 if args.progress_output:
  p=ROOT/'tests/fixtures/raft_progress_original.json.gz';p.write_bytes(gzip.compress(json.dumps(dict(cases=progress,provenance=provenance,cpu=run.provenance),separators=(',',':')).encode(),mtime=0));print('Progress fixture',len(progress),p.stat().st_size,'bytes')
if __name__=='__main__':main()
