#!/usr/bin/env python3
"""Extract full original Fort Laramie winter preparation and snowbound travel."""
import csv,gzip,hashlib,json,zipfile
from pathlib import Path
from analyze_reference_tas import variables
ROOT=Path(__file__).resolve().parents[1]
def main():
 folder=ROOT/'tests/build/tas-replay';capture=folder/'snow88-laramie';m=json.loads((capture/'replay_manifest.json').read_text());meta=json.loads((folder/'snow88-laramie.json').read_text());assert not m['core_modified']and m['snow_trace']and m['rng_trace'];assert m['movie_sha256']==meta['movie_sha256']==hashlib.sha256((folder/'snow88-laramie.bk2').read_bytes()).hexdigest()
 for n in ('snapshots.zip','snow.tsv','lowram.bin.gz'):assert hashlib.sha256((capture/n).read_bytes()).hexdigest()==m['capture_files'][n]
 baseline=json.loads((folder/'full/replay_manifest.json').read_text());assert hashlib.sha256((folder/'full/lowram.bin.gz').read_bytes()).hexdigest()==baseline['capture_files']['lowram.bin.gz']
 with zipfile.ZipFile(ROOT/'reference/adelikat-oregontrail.bk2')as z:original=[s for s in z.read('Input Log.txt').decode().splitlines()if s.startswith('|')]
 with zipfile.ZipFile(folder/'snow88-laramie.bk2')as z:assert [s for s in z.read('Input Log.txt').decode().splitlines()if s.startswith('|')][:meta['unchanged_prefix_frames']]==original[:meta['unchanged_prefix_frames']]
 with gzip.open(capture/'lowram.bin.gz','rb')as actual,gzip.open(folder/'full/lowram.bin.gz','rb')as old:
  left=meta['unchanged_prefix_frames']*4096
  while left:
   n=min(left,1<<20);assert actual.read(n)==old.read(n);left-=n
 identity=dict(status='PASS',unchanged_prefix_frames=meta['unchanged_prefix_frames'],identical_lowram_bytes=meta['unchanged_prefix_frames']*4096);(capture/'prefix_identity.json').write_text(json.dumps(identity,indent=2)+'\n')
 rests=[];groups=[];current=None;prepared=arrived=None;bounds=0
 with zipfile.ZipFile(capture/'snapshots.zip')as z:
  for row in csv.DictReader((capture/'snow.tsv').open(),delimiter='\t'):
   kind=row['tag'].split('_',1)[1];v=variables(z.read('snow/'+row['tag']+'.bin'));assert v;entry=dict(row=row,state=v);s=v['scalars']
   if kind=='rest':rests.append(dict(before=entry))
   elif kind=='rest_end':rests[-1]['after']=entry
   elif kind=='prepared':prepared=entry
   elif kind=='scan'and not s['SD']:assert current is None;current=dict(before=entry,nested=[],nested_scans=[],events=[],scans=[],delays=[])
   elif current is not None:
    if kind=='scan'and s['SD']:current['nested_scans'].append(entry)
    elif kind=='event':current['events'].append(entry);bounds+=row['line']=='10000'
    elif kind=='scanned'and not s['SD']:current['scans'].append(entry);current['scanned']=entry
    elif kind=='delay_done':current['delays'].append(entry)
    elif kind=='after':
     if s['SD']:current['nested'].append(entry)
     else:current['after']=entry;assert len(current['scans'])==15 and len(current['nested'])==len(current['nested_scans']);groups.append(current);current=None
   if kind=='arrived':arrived=entry
 assert prepared and arrived and current is None and bounds>0;assert len(rests)==25 and sum(int(r['before']['state']['scalars']['SD'])for r in rests)==217
 first=rests[0]['before']['state'];assert first['arrays']['I']['values'][2:9]==[8,20,0,3,3,3,2000];assert round(first['scalars']['MY']*20)==11358 and first['scalars']['P']==1 and first['scalars']['R']==3
 data=dict(provenance=m,metadata=meta,prefix_identity=identity,rests=rests,prepared=prepared,groups=groups,arrived=arrived,snowbound_events=bounds,scope='Original boot/TAS prefix followed by keyboard-only provisioning,217 rest days, steady winter travel through snowbound recovery to Independence Rock. Port tests use labeled initial rest/travel checkpoints, with no later state replacement within each window. Presentation clocks/pixels and arbitrary routes excluded.')
 out=ROOT/'tests/fixtures/snowbound_original.json.gz';out.write_bytes(gzip.compress(json.dumps(data,separators=(',',':')).encode(),mtime=0));print('Snowbound original:',len(groups),'travel days,',sum(len(g['nested'])for g in groups),'nested rest days,',bounds,'snowbound events, fixture bytes',out.stat().st_size)
if __name__=='__main__':main()
