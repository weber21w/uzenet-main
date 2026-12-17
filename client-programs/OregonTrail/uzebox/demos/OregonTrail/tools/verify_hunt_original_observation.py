#!/usr/bin/env python3
"""Check fresh original armed/moving observation against frozen hunt evidence."""
import csv,gzip,hashlib,json,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 results=[];folder=ROOT/'tests/build/tas-replay'
 for name in ('armed','moving'):
  capture=folder/('hunt90-'+name+'-audio');manifest=json.loads((capture/'replay_manifest.json').read_text());assert not manifest['core_modified']and manifest['hunt_trace'];game=json.loads((ROOT/'tests/fixtures'/('hunt_'+name+'_original.json')).read_text())
  for n in ('snapshots.zip','hunt.tsv','lowram.bin.gz','hunt_audio.json'):assert hashlib.sha256((capture/n).read_bytes()).hexdigest()==manifest['capture_files'][n]
  assert manifest['movie_sha256']==game['source_movie_sha256'];rows=list(csv.DictReader((capture/'hunt.tsv').open(),delimiter='\t'));ticks=[r for r in rows if r['kind']=='tick'];assert len(ticks)==2500
  prefix=2286*4096
  with gzip.open(capture/'lowram.bin.gz','rb')as actual,gzip.open(folder/'full/lowram.bin.gz','rb')as baseline:
   left=prefix
   while left:
    n=min(left,1<<20);assert actual.read(n)==baseline.read(n);left-=n
  with zipfile.ZipFile(capture/'snapshots.zip')as z:
   for r,t in zip(ticks,game['ticks']):
    assert int(r['tick'])==t['tick']and int(r['cycles'])==t['cycles']and int(r['frame'])==t['frame'];assert r['state'].lower()==t['rng']and int(r['ammo'])==t['ammo']and int(r['score'])==t['score'];raw=z.read('hunt/'+r['tick'].zfill(4)+'_E0B3.bin');assert raw[0xdf7:0xe3e].hex()==t['actor_state_edf7_ee3d'];assert hashlib.sha256(z.read('hunt/'+r['tick'].zfill(4)+'_HGR.bin')).hexdigest()==t['hgr_sha256']
  audio=json.loads((capture/'hunt_audio.json').read_text());assert audio['ticks']==2500 and audio['speaker_edges']==0
  results.append(dict(scenario=name,ticks=2500,source_tick_state_rng_pixels_cycles_and_fields_unchanged=True,prefix_identical_lowram_bytes=prefix,observed_speaker_state_edges=audio['speaker_edges'],pcm_samples_available=audio['samples'],speaker_bookkeeping_updates=audio['speaker_updates'],scope='Read-only reflection observes speaker state before each original instruction. No state edges in these complete shooting runs. Headless core exposes no PCM samples here; this is not an acoustic waveform measurement. Bookkeeping updates are not counted as speaker port accesses.'))
 report=dict(status='PASS',runs=results,scope='Fresh original unmodified-core armed/moving replays reproduce all5000 frozen tick states, cycles, frame numbers and HGR hashes while adding observational speaker-state logging. This preserves old gameplay evidence; physical analog audio remains separate.');(ROOT/'tests/results/hunt_original_observation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
