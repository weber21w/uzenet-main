#!/usr/bin/env python3
"""Independent original950 loss work and dialog stages; labeled boundary mutations."""
import argparse,csv,gzip,hashlib,json,random,zipfile
from analyze_reference_tas import variables
from applesoft_float import encode
from build_raft_resume_vectors import tables
from raft_loss_oracle import ROOT,loss_clock
from raft_dialog_oracle import dialog_clock
from raft_resume_oracle import resume_clock

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--cases',type=int,default=2048);args=ap.parse_args();gen=random.Random(0x950082)
 folder=ROOT/'tests/build/tas-replay/raft-progress-stationary81';m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified']
 for name in ('snapshots.zip','raft.tsv','raft_resume.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==m['capture_files'][name]
 rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'));row=next(r for r in rows if r['tick']=='226' and r['line']=='950');entries=[]
 with zipfile.ZipFile(folder/'snapshots.zip') as z,loss_clock() as roll,dialog_clock() as dialog,resume_clock() as resume:
  original=z.read('raft/0226_950.bin');donors=[]
  for tick in (1,180,205,226):
   raw=bytearray(z.read(f'raft/{tick:04}_1070.bin'));raw[0xb8:0xba]=original[0xb8:0xba];raw[0x75:0x77]=original[0x75:0x77]
   r=dict(row);r['sp']=next(r['sp'] for r in rows if int(r['tick'])==tick and r['line']=='1070');donors.append((tick,raw,z.read(f'raft_lc/{tick:04}_1070.bin'),r))
  for i in range(args.cases+1):
   if i==0:tick,before,card,r=226,bytearray(original),z.read('raft_lc/0226_1070.bin'),row
   else:
    tick,raw,card,r=gen.choice(donors);before=bytearray(raw);sc,ar,_=tables(before)
    bounds=((0,1,2,9,10,30,99),(0,1,2,19,20,100,500,1000),(0,1,2,3,9),(0,1,2,3,9),(0,1,2,3,9),(0,1,2,9,10,100,999,1000,2000))
    for j,values in enumerate(bounds):before[ar['I']+(j+3)*5:ar['I']+(j+4)*5]=encode(0 if i%16==0 else gen.choice(values))
    before[201:206]=bytes((gen.randrange(118,129),gen.randrange(128),gen.randrange(256),gen.randrange(256),gen.randrange(256)))
   after,ph=roll(before,card,r);b=variables(before);a=variables(after);_,_,count=tables(before);_,_,aftercount=tables(after)
   entry=dict(original=i==0,checkpoint_tick=tick,before=b,after=a,variables=count,after_variables=aftercount,roll_cycles=ph[2],random_calls=roll.random_calls,mutations=[] if i==0 else ['1070 control pointer to original950','inventory','RND seed'])
   if i<65:
    out,dp=dialog(before,card,r,stop_line=960);ready_card=dialog.card;entry.update(phase_cycles=dp,events=dialog.progress,before_hgr=bytes(before[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192)for x in range(40)).hex())
    assert variables(out)['arrays']['I']==a['arrays']['I']
    if int(a['scalars']['Z']):
     accepted,_=dialog(before,card,r,accept=True);restored,rp=resume(accepted,dialog.card,dialog.accepted_row,stop_line=960);entry['restore_cycles']=rp[-1]
    if i==0:
     ready=next(q for q in csv.DictReader((folder/'raft_resume.tsv').open(),delimiter='\t') if q['tick']=='226' and q['kind']=='ready');assert dp[-1]==int(ready['cycles'])-int(row['cycles'])
     assert ready_card==z.read('raft_resume/0226_ready_lc.bin')
     expected=z.read('raft_resume/0226_ready.bin');assert all(v==w or 0x100<=j<0x100+int(ready['sp']) for j,(v,w)in enumerate(zip(out,expected)))
     assert variables(restored)==variables(z.read('raft/0226_960.bin'))
   entries.append(entry)
   if i and i%512==0:print('missed source boundaries',i,flush=True)
 data=dict(cases=entries,provenance=dict(capture=folder.name,capture_files=m['capture_files'],core_modified=False,oracle=roll.provenance),scope='One unmodified original950 replay plus labeled source-boundary mutations. No guest opcodes changed. Original interpreter executes actual RNG, strings, GUI and HGR; not general heap-GC coverage.')
 path=ROOT/'tests/fixtures/raft_missed_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print(path,len(entries),path.stat().st_size)
if __name__=='__main__':main()
