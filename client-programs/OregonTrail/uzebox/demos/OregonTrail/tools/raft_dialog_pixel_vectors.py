"""Additional independent original missed-landing dialog framebuffer pair."""
import csv,hashlib,json,zipfile
from analyze_reference_tas import variables
from raft_dialog_oracle import ROOT,dialog_clock
def append_missed(data):
 if any(e.get('type')=='missed_landing' for e in data['cases']):return
 folder=ROOT/'tests/build/tas-replay/raft-dialog-stationary79';m=json.loads((folder/'replay_manifest.json').read_text())
 assert not m['core_modified']
 for name in ('snapshots.zip','raft.tsv','raft_resume.tsv'):assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==m['capture_files'][name]
 row=next(r for r in csv.DictReader((folder/'raft.tsv').open(),delimiter='\t') if r['tick']=='226' and r['line']=='950')
 ready=next(r for r in csv.DictReader((folder/'raft_resume.tsv').open(),delimiter='\t') if r['tick']=='226' and r['kind']=='ready')
 with zipfile.ZipFile(folder/'snapshots.zip') as z:
  before=z.read('raft/0226_950.bin');expected=z.read('raft_resume/0226_ready.bin');card=z.read('raft_lc/0226_1070.bin')
  with dialog_clock() as run:
   out,ph=run(before,card,row);assert ph[-1]==int(ready['cycles'])-int(row['cycles'])
   assert all(a==b or 0x100<=i<0x100+int(ready['sp']) for i,(a,b) in enumerate(zip(out,expected)))
   assert run.card==z.read('raft_resume/0226_ready_lc.bin')
 b=variables(before);after=variables(expected);loss=[int(a-c) for a,c in zip(b['arrays']['I']['values'][2:9],after['arrays']['I']['values'][2:9])]
 plural=('oxen','sets of clothing','bullets','wagon wheels','wagon axles','wagon tongues','pounds of food');singular=('ox','set of clothing','bullet','wagon wheel','wagon axle','wagon tongue','pound of food')
 records=[str(n)+' '+(singular[i] if n==1 else plural[i]) for i,n in enumerate(loss) if n]
 assert len(records)==int(after['scalars']['Z'])
 b['scalars'].update({'A$':'The raft has missed the landing.','Z$':'  You have lost:','Z':len(records)})
 b['arrays']['T$']['values']=records+['']*(11-len(records))
 def hgr(raw):return bytes(raw[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40)).hex()
 data['cases'].append(dict(capture='raft-dialog-stationary79',tick=226,type='missed_landing',original=True,before=b,before_hgr=hgr(before),after_hgr=hgr(expected),source_cycles=ph[-1],scope='Original950 through first poll, independently matched cycles/RAM/LC. Loss text reconstructed from verified inventory differences and source pluralization.'))
 data['original_count']+=1
