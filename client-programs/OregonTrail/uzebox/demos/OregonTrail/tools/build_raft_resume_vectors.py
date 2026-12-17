#!/usr/bin/env python3
"""Capture original resume work on new labeled party/window/rock boundaries.

Only a development generator uses ROM/captures; the fixture is self-contained.
Synthetic cases are boundary executions, not complete input-only games.
"""
import argparse,csv,gzip,hashlib,json,random,zipfile
from analyze_reference_tas import variables
from applesoft_float import encode
from raft_resume_oracle import resume_clock,ROOT

def tables(raw):
 begin=int.from_bytes(raw[0x69:0x6b],'little');array=int.from_bytes(raw[0x6b:0x6d],'little');end=int.from_bytes(raw[0x6d:0x6f],'little');scalars={};arrays={}
 for p in range(begin,array,7):
  a,b=raw[p:p+2];name=chr(a&127)+(chr(b&127) if b&127 else '')+('$' if b&128 else '')
  if not a&128:scalars[name]=p+2
 p=array
 while p<end:
  a,b=raw[p:p+2];name=chr(a&127)+(chr(b&127) if b&127 else '')+('$' if b&128 else '');arrays[name]=p+5+2*raw[p+4];p+=int.from_bytes(raw[p+2:p+4],'little')
 return scalars,arrays,(array-begin)//7

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--cases',type=int,default=2048);args=ap.parse_args();gen=random.Random(0x750770);original=[];donors=[];matrix=[];provenance=[]
 with resume_clock() as oracle:
  for capture in ('raft-resume74','raft-resume-stationary74'):
   folder=ROOT/'tests/build/tas-replay'/capture;manifest=json.loads((folder/'replay_manifest.json').read_text());assert not manifest['core_modified'] and manifest['raft_resume_trace']
   for name in ('snapshots.zip','raft_resume.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==manifest['capture_files'][name]
   groups={}
   for row in csv.DictReader((folder/'raft_resume.tsv').open(),delimiter='\t'):groups.setdefault(int(row['tick']),{})[row['kind']]=row
   with zipfile.ZipFile(folder/'snapshots.zip') as z:
    for tick,g in groups.items():
     if 'next' not in g or 'compacted' not in g:continue
     tag=f'raft_resume/{tick:04}';before=z.read(tag+'_accepted.bin');card=z.read(tag+'_accepted_lc.bin');expected=z.read(tag+'_next.bin');after,phases=oracle(before,card,g['accepted']);wanted=[int(g[k]['cycles'])-int(g['accepted']['cycles']) for k in ('restored','compacted','next')]
     assert phases==wanted and variables(after)==variables(expected),(capture,tick,phases,wanted)
     assert after[0x3a85:0x3ab5]==expected[0x3a85:0x3ab5]
     restored=z.read(tag+'_restored.bin');assert variables(restored)==variables(before) or variables(restored)['scalars']['NP']==variables(before)['scalars']['NP']
     _,_,count=tables(before)
     original.append(dict(capture=capture,tick=tick,before=variables(before),after=variables(after),variables=count,phase_cycles=phases,graphics_cycles=oracle.graphics_cycles,before_dpb=before[0x3a85:0x3ab5].hex(),after_dpb=after[0x3a85:0x3ab5].hex()))
     donors.append((capture,tick,before,card,g['accepted']))
   provenance.append(dict(capture=capture,movie_sha256=manifest['movie_sha256'],snapshots_sha256=manifest['capture_files']['snapshots.zip'],core_dll_sha256=manifest['core_dll_sha256'],core_modified=False))
  for i in range(args.cases):
   capture,tick,raw,card,row=gen.choice(donors);before=bytearray(raw);sc,ar,count=tables(before);population=gen.randrange(1,6);mask=gen.randrange((1<<population)-1) # Keep at least one survivor.
   conditions=[-2 if mask&(1<<n) else gen.choice((0,-1)) for n in range(5)];records=gen.randrange(10);hp=gen.randrange(18);rock=gen.choice((-1,0,1))
   for name,value in (('NP',population),('Z',records),('HP',hp),('RO',rock),('Y2',70+9*records)):before[sc[name]:sc[name]+5]=encode(value)
   before[7711]=31+9*records
   for n,c in enumerate(conditions):before[ar['H1']+n*5:ar['H1']+n*5+5]=encode(c)
   # Reserve valid heap space for independent strings, below current FRETOP.
   top=int.from_bytes(before[0x6f:0x71],'little')-64;assert top>int.from_bytes(before[0x6d:0x6f],'little')+64
   before[0x6f:0x71]=top.to_bytes(2,'little')
   for n in range(5):
    name=''.join(gen.choice('ABCDEFGHIJKLMNOPQRSTUVWXYZ') for _ in range(gen.randrange(1,10)));p=top+10*n;before[p:p+len(name)]=name.encode();before[ar['N$']+3*n:ar['N$']+3*n+3]=bytes([len(name)])+p.to_bytes(2,'little')
   after,phases=oracle(before,card,row);b=variables(before);a=variables(after)
   assert a['random_state']==b['random_state'] and a['scalars']['TC']==b['scalars']['TC']
   matrix.append(dict(capture=capture,checkpoint_tick=tick,mutations=['population/H1','name lengths/heap reservation','saved window records/height','HP/RO'],before=b,after=a,variables=count,phase_cycles=phases,graphics_cycles=oracle.graphics_cycles,before_dpb=before[0x3a85:0x3ab5].hex(),after_dpb=after[0x3a85:0x3ab5].hex()))
   if (i+1)%512==0:print('Resume source cases',i+1,flush=True)
 data=dict(original=original,cases=matrix,provenance=provenance,cpu=oracle.provenance,scope='Original instructions from accepted loss-dialog return through restore, source compaction, rock removal and next1070. Independently mutated boundary cases retain source code and sprite history; no full new original games or exact arbitrary heap/GC timing claimed.')
 path=ROOT/'tests/fixtures/raft_resume_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Resume fixture',len(original),'unaltered paths,',len(matrix),'new cases,',path.stat().st_size,'bytes')
if __name__=='__main__':main()
