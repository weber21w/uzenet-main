#!/usr/bin/env python3
"""Extract complete keyboard-only river branches from the unmodified original."""
import csv,gzip,hashlib,json,zipfile
from pathlib import Path
from analyze_reference_tas import variables
from build_river_reference_movies import ROOT,SCENARIOS

def main():
 folder=ROOT/'tests/build/tas-replay';cases=[];identities=[]
 baseline_manifest=json.loads((folder/'full/replay_manifest.json').read_text());assert hashlib.sha256((folder/'full/lowram.bin.gz').read_bytes()).hexdigest()==baseline_manifest['capture_files']['lowram.bin.gz']
 original=ROOT/'reference/adelikat-oregontrail.bk2'
 with zipfile.ZipFile(original)as z:original_frames=[r for r in z.read('Input Log.txt').decode().splitlines()if r.startswith('|')]
 for name,(prefix,camps,method)in SCENARIOS.items():
  capture=folder/('river86-'+name);manifest=json.loads((capture/'replay_manifest.json').read_text());metadata=json.loads((folder/('river86-'+name+'.json')).read_text())
  movie=folder/('river86-'+name+'.bk2');assert hashlib.sha256(movie.read_bytes()).hexdigest()==metadata['movie_sha256'];assert hashlib.sha256(original.read_bytes()).hexdigest()==metadata['original_movie_sha256']
  with zipfile.ZipFile(movie)as z:assert [r for r in z.read('Input Log.txt').decode().splitlines()if r.startswith('|')][:prefix]==original_frames[:prefix]
  assert manifest['core_modified']is False and manifest['river_trace']and manifest['rng_trace'];assert manifest['movie_sha256']==metadata['movie_sha256']
  for n in ('snapshots.zip','river.tsv','rng.tsv','lowram.bin.gz'):assert hashlib.sha256((capture/n).read_bytes()).hexdigest()==manifest['capture_files'][n]
  with gzip.open(capture/'lowram.bin.gz','rb')as actual,gzip.open(folder/'full/lowram.bin.gz','rb')as baseline:
   count=prefix*4096;remaining=count
   while remaining:
    n=min(remaining,1<<20);assert actual.read(n)==baseline.read(n),(name,'prefix changed',count-remaining);remaining-=n
  identity=dict(scenario=name,unchanged_prefix_frames=prefix,identical_lowram_bytes=count,status='PASS');identities.append(identity);(capture/'prefix_identity.json').write_text(json.dumps(identity,indent=2)+'\n')
  rows=list(csv.DictReader((capture/'river.tsv').open(),delimiter='\t'));group=max(int(r['tag'].split('_')[0])for r in rows);rows=[r for r in rows if int(r['tag'].split('_')[0])==group]
  with zipfile.ZipFile(capture/'snapshots.zip')as z:
   phases={};phase_rows={}
   for row in rows:
    kind=row['tag'].split('_',2)[2];v=variables(z.read('river/'+row['tag']+'.bin'));assert v is not None
    phases.setdefault(kind,[]).append(v);phase_rows.setdefault(kind,[]).append(row)
   assert all(len(phases[k])==1 for k in ('entry','river','resolved','bank','animated','finished','returned'))
   assert len(phases['menu'])==camps+1,(name,'camp choices',len(phases['menu']));assert int(phases['choice'][0]['scalars']['V'])==method
   single={k:v[0]for k,v in phases.items()if k not in ('menu','method','death')};single['method']=phases['method'][0]
   if method==3:
    assert len(phases['method'])==2;single['accepted']=phases['method'][1];days=int(single['accepted']['scalars']['X'])
   else:days=0
   calls=list(csv.DictReader((capture/'rng.tsv').open(),delimiter='\t'))
   # CROSS begins after the resolution's final RND. Its first bank seed is the
   # exact resolved state, so delimit by the observed 50070/50080/50060 runs.
   begin=next(i for i,r in enumerate(calls)if int(r['frame'])>=int(phase_rows['resolved'][0]['frame'])and r['line']in ('50070','50080','50060'))
   animation=[]
   for r in calls[begin:]:
    if r['line']not in ('50070','50080','50060'):break
    animation.append(r)
   assert animation and animation[0]['seed_before'].lower()==single['resolved']['random_state']
   assert animation[-1]['seed_after'].lower()==single['animated']['random_state']
   cases.append(dict(scenario=name,method=method,camp_days=camps,ferry_days=days,phases=single,menus=phases['menu'],death_calls=len(phases.get('death',[])),phase_rows=phase_rows,animation_draws=animation,metadata=metadata,provenance=manifest))
   print(name,'camps',camps,'ferry',days,'deaths',len(phases.get('death',[])),'animation draws',len(animation),flush=True)
 data=dict(cases=cases,prefix_identity=identities,scope='Four complete original river crossings after unchanged TAS prefixes, keyboard-only choices, no guest state/code patches. Original rules, rest, animation RNG and drowning compaction are observed; port tests use labeled initial crossing checkpoints. Presentation timing/pixels and unobserved branches are excluded.')
 path=ROOT/'tests/fixtures/river_branches_original.json.gz';path.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Fixture bytes',path.stat().st_size)
if __name__=='__main__':main()
