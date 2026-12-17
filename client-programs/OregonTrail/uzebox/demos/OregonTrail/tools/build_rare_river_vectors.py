#!/usr/bin/env python3
"""Capture complete original rare river choices, rejection returns and outcomes."""
import csv,gzip,hashlib,json,zipfile
from build_rare_river_movies import ROOT,SCENARIOS
from analyze_reference_tas import variables

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
 folder=ROOT/'tests/build/tas-replay';cases=[];baseline=json.loads((folder/'full/replay_manifest.json').read_text());assert digest(folder/'full/lowram.bin.gz')==baseline['capture_files']['lowram.bin.gz']
 with zipfile.ZipFile(ROOT/'reference/adelikat-oregontrail.bk2')as z:original=[s for s in z.read('Input Log.txt').decode().splitlines()if s.startswith('|')]
 for name,spec in SCENARIOS.items():
  capture=folder/('river89-'+name);m=json.loads((capture/'replay_manifest.json').read_text());meta=json.loads((folder/('river89-'+name+'.json')).read_text());prefix=spec['prefix'];assert not m['core_modified']and m['river_trace']and m['rng_trace'];assert m['movie_sha256']==meta['movie_sha256']==digest(folder/('river89-'+name+'.bk2'))
  for n in ('snapshots.zip','river.tsv','rng.tsv','lowram.bin.gz'):assert digest(capture/n)==m['capture_files'][n]
  with zipfile.ZipFile(folder/('river89-'+name+'.bk2'))as z:assert [s for s in z.read('Input Log.txt').decode().splitlines()if s.startswith('|')][:prefix]==original[:prefix]
  with gzip.open(capture/'lowram.bin.gz','rb')as actual,gzip.open(folder/'full/lowram.bin.gz','rb')as old:
   remaining=prefix*4096
   while remaining:
    n=min(remaining,1<<20);assert actual.read(n)==old.read(n);remaining-=n
  identity=dict(status='PASS',unchanged_prefix_frames=prefix,identical_lowram_bytes=prefix*4096);(capture/'prefix_identity.json').write_text(json.dumps(identity,indent=2)+'\n')
  rows=list(csv.DictReader((capture/'river.tsv').open(),delimiter='\t'));group=max(int(r['tag'].split('_')[0])for r in rows);rows=[r for r in rows if int(r['tag'].split('_')[0])==group];phases={}
  with zipfile.ZipFile(capture/'snapshots.zip')as z:
   for row in rows:
    kind=row['tag'].split('_',2)[2];state=variables(z.read('river/'+row['tag']+'.bin'));assert state;phases.setdefault(kind,[]).append(dict(row=row,state=state))
  assert all(len(phases[k])==1 for k in ('entry','river','resolved','bank','animated','finished','returned')),(name,{k:len(v)for k,v in phases.items()})
  assert len(phases['menu'])==spec['camps']+len(spec['choices']),(name,'menu returns',len(phases['menu']))
  assert [int(e['state']['scalars']['V'])for e in phases['choice']]==[c[0]for c in spec['choices']]
  resolved=phases['resolved'][0];animated=phases['animated'][0];calls=list(csv.DictReader((capture/'rng.tsv').open(),delimiter='\t'));animation=[]
  # Delimit CROSS by the exact resolution/animation RNG states as well as
  # frame and BASIC line; RIVER mud/rough routines share some line numbers.
  begin=next(i for i,r in enumerate(calls)if int(r['frame'])>=int(resolved['row']['frame'])and r['seed_before'].lower()==resolved['state']['random_state']and r['line']in ('50070','50080','50060'))
  for r in calls[begin:]:
   assert r['line']in ('50070','50080','50060'),(name,r);animation.append(r)
   if r['seed_after'].lower()==animated['state']['random_state']:break
  assert animation and animation[0]['seed_before'].lower()==resolved['state']['random_state']and animation[-1]['seed_after'].lower()==animated['state']['random_state']
  cases.append(dict(scenario=name,spec=spec,metadata=meta,provenance=m,prefix_identity=identity,phases=phases,animation_draws=animation));print(name,'menu states',len(phases['menu']),'outcome',resolved['state']['scalars']['A$'],'animation draws',len(animation),flush=True)
 data=dict(cases=cases,scope='Complete input-only original river histories following unchanged TAS prefixes. Native/AVR initial crossing checkpoints are labeled; no later state injection. Includes normal menu rejection/decline returns, camp/rest, outcome, animation RNG and compaction. Presentation clocks/pixels and hardware excluded.')
 out=ROOT/'tests/fixtures/rare_rivers_original.json.gz';out.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Fixture bytes',out.stat().st_size)
if __name__=='__main__':main()
