#!/usr/bin/env python3
"""Preserve original HGR hashes and state-fed continuous renderer scenarios."""
import ctypes as C,gzip,hashlib,json,zipfile
from pathlib import Path
from analyze_reference_tas import variables
from party_wire import Raft
ROOT=Path(__file__).resolve().parents[1]
def main():
 scenarios=[]
 def hgr(raw):return bytes(raw[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x] for y in range(192) for x in range(40))
 for capture in ['raft-stationary-glide','raft-drift-exact-clock']:
  folder=ROOT/'tests/build/tas-replay'/capture;manifest=json.loads((folder/'replay_manifest.json').read_text());snapshots=folder/'snapshots.zip'
  assert not manifest['core_modified'] and hashlib.sha256(snapshots.read_bytes()).hexdigest()==manifest['capture_files']['snapshots.zip']
  frames=[];visible=0
  with zipfile.ZipFile(snapshots) as z:
   for name in z.namelist():
    if name.startswith('raft/') and name.endswith('_1170.bin'):
     raw=z.read(name);v=variables(raw);s=v['scalars'];a=v['arrays'];r=Raft();r.tick=int(s['TC']);r.position=int(s['HP']);r.direction=int(s['DI']);visible|=int(r.position!=16);r.visible=visible
     for i in range(2):r.rock_x[i]=int(a['RX']['values'][i]);r.rock_y[i]=int(a['RY']['values'][i]);r.rock_active[i]=int(a['FL']['values'][i])
     r.sign_active=int(a['FL']['values'][2]);r.trail_active=int(a['FL']['values'][3]);r.sign_x=int(s.get('SX',0));r.sign_y=int(s.get('SY',0));r.trail_x=int(s.get('TX',0));r.trail_y=int(s.get('TY',0))
     frame={'state':bytes(r).hex(),'hgr_sha256':hashlib.sha256(hgr(raw)).hexdigest(),'source_snapshot':name}
     if s['CO'] and s['RO']!=-1:frame['remove_rock']=int(s['RO'])
     frames.append(frame)
    elif name.startswith('glide/'):
     raw=z.read(name);frames.append({'position':int(variables(raw)['scalars']['A']),'hgr_sha256':hashlib.sha256(hgr(raw)).hexdigest(),'source_snapshot':name})
  scenarios.append({'capture':capture,'provenance':manifest,'frames':frames})
 result={'scenarios':scenarios,'scope':'Actual C renderer with continuous saved-background history versus unmodified original HGR at FLOAT1170 and after FLOAT960 PUTP. State-fed rendering; logical tick/RNG and real-time cadence are separate checks.'}
 path=ROOT/'tests/fixtures/raft_render_original.json.gz';path.write_bytes(gzip.compress(json.dumps(result,separators=(',',':')).encode(),mtime=0));print('Original raft render fixture:',sum(len(s['frames']) for s in scenarios),'frames,',path.stat().st_size,'bytes')
if __name__=='__main__':main()
