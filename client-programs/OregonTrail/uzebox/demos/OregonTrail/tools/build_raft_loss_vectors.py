#!/usr/bin/env python3
"""Original rolling/player boundary matrix; development ROM/captures only."""
import argparse,csv,gzip,hashlib,json,random,zipfile
from analyze_reference_tas import variables
from applesoft_float import encode
from build_raft_resume_vectors import tables
from raft_loss_oracle import loss_clock,ROOT

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--cases',type=int,default=2048);args=ap.parse_args();gen=random.Random(0x700740);original=[];donors=[];cases=[];provenance=[]
 with loss_clock() as oracle:
  for capture in ('raft-resume74','raft-resume-stationary74'):
   folder=ROOT/'tests/build/tas-replay'/capture;m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified']
   for name in ('snapshots.zip','raft.tsv','raft_detail.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==m['capture_files'][name]
   rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'));details=list(csv.DictReader((folder/'raft_detail.tsv').open(),delimiter='\t'))
   with zipfile.ZipFile(folder/'snapshots.zip') as z:
    for row in rows:
     if row['line']!='1170':continue
     tick=int(row['tick']);raw=z.read(f'raft/{tick:04}_1170.bin');b=variables(raw)
     if not b['scalars']['CO']:continue
     card=z.read(f'raft_lc/{tick:04}_1170.bin');after,ph=oracle(raw,card,row,int(b['scalars']['KE'])&127);expected=z.read(f'raft/{tick:04}_750.bin');base=int(row['cycles']);wanted=[int(next(e for e in details if int(e['tick'])==tick and e['line']==str(line))['cycles'])-base for line in (740,750)]
     assert ph[:2]==wanted and variables(after)==variables(expected),(capture,tick,ph,wanted)
     sc,_,count=tables(raw);start=int.from_bytes(raw[0x69:0x6b],'little');idx={name:(address-2-start)//7 for name,address in sc.items()}
     original.append(dict(capture=capture,tick=tick,before=b,after=variables(after),variables=count,indices=idx,phase_cycles=ph,notes=oracle.notes,random_calls=oracle.random_calls))
     donors.append((capture,tick,raw,card,row))
   provenance.append(dict(capture=capture,movie_sha256=m['movie_sha256'],source_snapshots_sha256=m['capture_files']['snapshots.zip'],core_dll_sha256=m['core_dll_sha256'],core_modified=False))
  for i in range(args.cases):
   cap,tick,raw,card,row=gen.choice(donors);before=bytearray(raw);sc,ar,count=tables(before);n=gen.randrange(1,6);rock=gen.choice((-1,0,1));sound=int(i%5!=0)
   for name,value in (('NP',n),('RO',rock)):before[sc[name]:sc[name]+5]=encode(value)
   before[975]=sound
   bounds=((0,1,2,3,8,10,20,30),(0,1,2,9,10,30,99),(0,1,2,19,20,100,500,1000),(0,1,2,3,9),(0,1,2,3,9),(0,1,2,3,9),(0,1,2,9,10,100,999,1000,2000))
   for j,values in enumerate(bounds):before[ar['I']+(j+2)*5:ar['I']+(j+3)*5]=encode(gen.choice(values))
   before[201:206]=bytes((gen.randrange(118,129),gen.randrange(128),gen.randrange(256),gen.randrange(256),gen.randrange(256)))
   # Keep valid source strings/layout; vary their lengths in reserved heap.
   top=int.from_bytes(before[0x6f:0x71],'little')-64;assert top>int.from_bytes(before[0x6d:0x6f],'little')+80;before[0x6f:0x71]=top.to_bytes(2,'little')
   for j in range(5):
    name=''.join(gen.choice('ABCDEFGHIJKLMNOPQRSTUVWXYZ') for _ in range(gen.randrange(1,10)));p=top+10*j;before[p:p+len(name)]=name.encode();before[ar['N$']+3*j:ar['N$']+3*j+3]=bytes([len(name)])+p.to_bytes(2,'little')
    if 'H1' in ar:before[ar['H1']+5*j:ar['H1']+5*j+5]=encode(gen.choice((0,-1)))
   after,ph=oracle(before,card,row);b=variables(before);a=variables(after);start=int.from_bytes(before[0x69:0x6b],'little');idx={name:(address-2-start)//7 for name,address in sc.items()}
   cases.append(dict(capture=cap,checkpoint_tick=tick,mutations=['population/H1','inventory','RND seed','names/heap reservation','rock slot','sound'],before=b,after=a,variables=count,indices=idx,sound=sound,phase_cycles=ph,notes=oracle.notes,random_calls=oracle.random_calls))
   if (i+1)%512==0:print('Original loss cases',i+1,flush=True)
 data=dict(original=original,cases=cases,provenance=provenance,cpu=oracle.provenance,scope='Independent original rolling/player boundary executions; source text/array layout and source RND are preserved. Synthetic checkpoints are not complete original games or general heap/GC coverage.')
 path=ROOT/'tests/fixtures/raft_loss_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Loss fixture',len(original),'original,',len(cases),'new boundaries,',path.stat().st_size,'bytes')
if __name__=='__main__':main()
