#!/usr/bin/env python3
"""Independent line900 final picture/gate, plus labeled sprite histories."""
import csv,gzip,hashlib,json,zipfile
from analyze_reference_tas import variables
from applesoft_float import encode
from build_raft_resume_vectors import tables
from raft_landing_oracle import ROOT,landing_clock
from raft_glide_oracle import glide_clock

def hgr(raw):return bytes(raw[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x]for y in range(192)for x in range(40))
def main():
 cases=[];provenance=[]
 def record(raw,card,row,**info):
  after,cycles=run(raw,card,row);assert len(run.steps)==1;step=run.steps[0];_,_,v=tables(raw);b=variables(raw);a=variables(after)
  assert b['random_state']==a['random_state']and b['arrays']['I']==a['arrays']['I'];assert b['scalars']['TC']==a['scalars']['TC'];assert step['hgr']==hgr(after).hex() and step['dpb']==after[0x3a85:0x3ab5].hex()
  e=dict(**info,before=b,after=a,variables=v,before_dpb=raw[0x3a85:0x3ab5].hex(),after_dpb=after[0x3a85:0x3ab5].hex(),before_hgr=hgr(raw).hex(),after_hgr=hgr(after).hex(),draw_start=step['start'],draw_end=step['end'],graphics_cycles=step['end']-step['start'],disk_gate=cycles)
  cases.append(e);return after
 with landing_clock()as run:
  folder=ROOT/'tests/build/tas-replay/raft-landing84';m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified']and m['raft_landing_trace']
  for n in ('snapshots.zip','raft.tsv','raft_landing.tsv','frames.tsv'):assert hashlib.sha256((folder/n).read_bytes()).hexdigest()==m['capture_files'][n]
  rows={r['kind']:r for r in csv.DictReader((folder/'raft_landing.tsv').open(),delimiter='\t')};tick=int(rows['entry']['tick'])
  modes=[r for r in csv.DictReader((folder/'frames.tsv').open(),delimiter='\t')if int(rows['entry']['frame'])<=int(r['frame'])<=int(rows['disk_gate']['frame'])];assert modes and all(r['text']=='False'and r['page2']=='True'for r in modes)
  with zipfile.ZipFile(folder/'snapshots.zip')as z:
   tag=f'raft_landing/{tick:04}_';raw=z.read(tag+'entry.bin');after=record(raw,z.read(tag+'entry_lc.bin'),rows['entry'],original=True,capture=folder.name,tick=tick,kind='normal',render_capture='raft-stationary-glide',render_tick=tick-1,mutations=[]);wanted=z.read(tag+'disk_gate.bin')
   e=cases[-1];base=int(rows['entry']['cycles']);assert [e['draw_start'],e['draw_end'],e['disk_gate']]==[int(rows[k]['cycles'])-base for k in ('draw_start','draw_end','disk_gate')];assert all(a==b or 0x100<=i<0x100+int(rows['disk_gate']['sp'])for i,(a,b)in enumerate(zip(after,wanted)));assert run.card==z.read(tag+'disk_gate_lc.bin');assert bytes.fromhex(e['after_hgr'])==hgr(z.read(tag+'draw_end.bin'));target=raw
  provenance.append(m)
  folder=ROOT/'tests/build/tas-replay/raft-progress-stationary81';m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified'];rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'));gate=next(r for r in csv.DictReader((folder/'raft_resume.tsv').open(),delimiter='\t')if r['tick']=='226'and r['kind']=='terminal')
  for n in ('snapshots.zip','raft.tsv','raft_resume.tsv'):assert hashlib.sha256((folder/n).read_bytes()).hexdigest()==m['capture_files'][n]
  with zipfile.ZipFile(folder/'snapshots.zip')as z,glide_clock()as glide:
   r960=next(r for r in rows if r['tick']=='226'and r['line']=='960');r900=next(r for r in rows if r['tick']=='226'and r['line']=='900');raw=z.read('raft/0226_960.bin');b,_=glide(raw,z.read('raft_resume/0226_accepted_lc.bin'),r960);assert variables(b)==variables(z.read('raft/0226_900.bin'))
   after=record(b,glide.card,r900,original=True,capture=folder.name,tick=226,kind='missed',render_capture='raft-stationary-glide',render_tick=225,glide_prefix=[16,17],mutations=[]);assert cases[-1]['disk_gate']==int(gate['cycles'])-int(r900['cycles']);expected=z.read('raft_resume/0226_terminal.bin');assert variables(after)==variables(expected)and hgr(after)==hgr(expected)and run.card==z.read('raft_resume/0226_terminal_lc.bin')
  provenance.append(m)
  for capture,ticks,render in (('raft-resume-stationary74',(1,60,180,225),'raft-stationary-glide'),('raft-resume74',(1,15,80,175,200),'raft-drift-exact-clock')):
   folder=ROOT/'tests/build/tas-replay'/capture;m=json.loads((folder/'replay_manifest.json').read_text());assert not m['core_modified']
   for n in ('snapshots.zip','raft.tsv'):assert hashlib.sha256((folder/n).read_bytes()).hexdigest()==m['capture_files'][n]
   rows=list(csv.DictReader((folder/'raft.tsv').open(),delimiter='\t'))
   with zipfile.ZipFile(folder/'snapshots.zip')as z:
    for tick in ticks:
     raw=bytearray(z.read(f'raft/{tick:04}_1170.bin'));row=next(r for r in rows if int(r['tick'])==tick and r['line']=='1170');card=z.read(f'raft_lc/{tick:04}_1170.bin');sc,_,_=tables(raw);raw[sc['HP']:sc['HP']+5]=encode(17);raw[0xb8:0xba]=target[0xb8:0xba];raw[0x75:0x77]=target[0x75:0x77]
     record(raw,card,row,original=False,capture=capture,tick=tick,kind='boundary',render_capture=render,render_tick=tick,mutations=['1170 control pointer to existing900','HP=17'])
   provenance.append(m)
 data=dict(cases=cases,provenance=provenance,oracle=run.provenance,scope='Two unmodified original900->33000 paths with independent cycle/frame/LC observations; nine labeled state boundaries. Disk reads and WIN startup after33000 excluded.')
 out=ROOT/'tests/fixtures/raft_landing_original.json.gz';out.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Source landing cases',len(cases),'preludes',sorted({e['draw_start']for e in cases}),'tails',sorted({e['disk_gate']-e['draw_end']for e in cases}),'graphics',sorted({e['graphics_cycles']for e in cases}))
if __name__=='__main__':main()
