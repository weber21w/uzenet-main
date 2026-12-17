#!/usr/bin/env python3
"""Extract continuous original rest-to-death and winter runs with exact provenance."""
import csv,gzip,hashlib,json,zipfile
from pathlib import Path
from analyze_reference_tas import variables
from build_survival_reference_movies import ROOT,SCENARIOS

def main():
 folder=ROOT/'tests/build/tas-replay';original=ROOT/'reference/adelikat-oregontrail.bk2';baseline=json.loads((folder/'full/replay_manifest.json').read_text());assert hashlib.sha256((folder/'full/lowram.bin.gz').read_bytes()).hexdigest()==baseline['capture_files']['lowram.bin.gz'];cases=[]
 with zipfile.ZipFile(original)as z:original_frames=[s for s in z.read('Input Log.txt').decode().splitlines()if s.startswith('|')]
 for name in SCENARIOS:
  capture=folder/('survival87-'+name);manifest=json.loads((capture/'replay_manifest.json').read_text());metadata=json.loads((folder/('survival87-'+name+'.json')).read_text());movie=folder/('survival87-'+name+'.bk2');assert manifest['core_modified']is False and manifest['survival_trace']and manifest['daily_trace']and manifest['rng_trace']
  assert manifest['movie_sha256']==metadata['movie_sha256']==hashlib.sha256(movie.read_bytes()).hexdigest();assert metadata['original_movie_sha256']==hashlib.sha256(original.read_bytes()).hexdigest()
  prefix=metadata['unchanged_prefix_frames']
  with zipfile.ZipFile(movie)as z:assert [s for s in z.read('Input Log.txt').decode().splitlines()if s.startswith('|')][:prefix]==original_frames[:prefix]
  for n in ('snapshots.zip','lowram.bin.gz','survival.tsv','rng.tsv'):assert hashlib.sha256((capture/n).read_bytes()).hexdigest()==manifest['capture_files'][n]
  with gzip.open(capture/'lowram.bin.gz','rb')as actual,gzip.open(folder/'full/lowram.bin.gz','rb')as before:
   left=prefix*4096
   while left:
    n=min(left,1<<20);assert actual.read(n)==before.read(n);left-=n
  identity=dict(status='PASS',prefix_frames=prefix,identical_lowram_bytes=prefix*4096);(capture/'prefix_identity.json').write_text(json.dumps(identity,indent=2)+'\n')
  rows=list(csv.DictReader((capture/'survival.tsv').open(),delimiter='\t'));blocks=[];current=None;terminal=None
  with zipfile.ZipFile(capture/'snapshots.zip')as z:
   for row in rows:
    kind=row['tag'].split('_',1)[1];v=variables(z.read('survival/'+row['tag']+'.bin'));assert v is not None
    entry=dict(row=row,state=v)
    if kind=='begin':
     assert current is None;current=dict(begin=entry,days=[],events=[]);assert int(v['scalars']['SD'])==9;blocks.append(current)
    elif kind=='day':assert current is not None;current['days'].append(dict(before=entry))
    elif kind=='after':assert current is not None and 'after'not in current['days'][-1];current['days'][-1]['after']=entry
    elif kind in ('medical','death'):current['events'].append(dict(kind=kind,**entry))
    elif kind=='terminal':terminal=entry;current['terminal']=entry;current=None
    elif kind=='end':
     assert current is not None and len(current['days'])==9 and all('after'in d for d in current['days']);current['end']=entry;current=None
   assert terminal is not None and int(terminal['state']['scalars']['NP'])==0,(name,'no terminal death')
   assert current is None;assert sum('terminal'in b for b in blocks)==1
   last=int(terminal['row']['day']);assert sum(len(b['days'])for b in blocks)==last
   if name=='winter':assert any(int(d['after']['state']['scalars']['AY'])==1849 and d['after']['state']['scalars']['AS']>0 for b in blocks for d in b['days']if'after'in d)
  cases.append(dict(scenario=name,blocks=blocks,terminal=terminal,days=last,prefix_identity=identity,metadata=metadata,provenance=manifest));print(name,'days',last,'blocks',len(blocks),'deaths',sum(e['kind']=='death'for b in blocks for e in b['events']),flush=True)
 data=dict(cases=cases,scope='Two complete original boot/TAS-prefix keyboard-only rest sequences through terminal medical death, including filling-ration starvation and bare-bones winter/year rollover. No original RAM/code/RNG/savestate patches. Port checks start from one labeled initial rest checkpoint and continue without later injections; movement/travel events and presentation timing are excluded.')
 out=ROOT/'tests/fixtures/survival_original.json.gz';out.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Fixture bytes',out.stat().st_size)
if __name__=='__main__':main()
