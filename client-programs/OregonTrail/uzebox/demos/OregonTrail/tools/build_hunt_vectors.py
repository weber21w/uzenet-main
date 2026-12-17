#!/usr/bin/env python3
"""Extract original hunting tick/call evidence from the input-only TAS variant."""
import argparse,csv,gzip,hashlib,json,statistics,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--capture',default='hunt',choices=('hunt','hunt-armed','hunt-moving'));args=ap.parse_args()
 folder=ROOT/'tests/build/tas-replay'/args.capture;manifest=json.loads((folder/'replay_manifest.json').read_text())
 assert manifest['hunt_trace'] and not manifest['core_modified']
 for name,digest in manifest['capture_files'].items():assert hashlib.sha256((folder/name).read_bytes()).hexdigest()==digest,name
 prefix=(9275 if args.capture=='hunt' else 2286)*4096
 assert gzip.decompress((folder/'lowram.bin.gz').read_bytes())[:prefix]==gzip.decompress((ROOT/'tests/build/tas-replay/full/lowram.bin.gz').read_bytes())[:prefix]
 rows=list(csv.DictReader((folder/'hunt.tsv').open(),delimiter='\t'));calls=[];pending=None;ticks=[]
 with zipfile.ZipFile(folder/'snapshots.zip') as z:
  zero=z.read('hunt/seed_zero.bin');basic=zero[0xc9:0xce];timer=int.from_bytes(zero[0x4e:0x50],'little')
  for row in rows:
   if row['kind']=='range_enter':
    assert pending is None;pending=row
   elif row['kind']=='range_exit':
    assert pending is not None
    calls.append({'limit':int(pending['A'])+256*int(pending['X']),'before':pending['state'].lower(),'after':row['state'].lower(),
     'result':int(row['A'])+256*int(row['X']),'cycles':int(row['cycles'])-int(pending['cycles'])})
    pending=None
   elif row['kind']=='tick':
    raw=z.read('hunt/'+row['tick'].zfill(4)+'_E0B3.bin')
    ticks.append({'tick':int(row['tick']),'frame':int(row['frame']),'cycles':int(row['cycles']),
     'timer':int(row['timer']),'ammo':int(row['ammo']),'score':int(row['score']),'rng':row['state'].lower(),
     'actor_state_edf7_ee3d':raw[0xdf7:0xe3e].hex()})
    hgr_name='hunt/'+row['tick'].zfill(4)+'_HGR.bin'
    if hgr_name in z.namelist():ticks[-1]['hgr_sha256']=hashlib.sha256(z.read(hgr_name)).hexdigest()
 exits=[r for r in rows if r['kind']=='exit'];assert len(ticks)==2500 and len(exits)==1
 assert [r['timer'] for r in ticks]==list(range(2500,0,-1))
 if args.capture=='hunt':assert all(r['ammo']==0 and r['score']==0 for r in ticks)
 elif args.capture=='hunt-armed':assert ticks[0]['ammo']==180 and ticks[-1]['ammo']==151 and ticks[-1]['score']==138
 else:assert ticks[0]['ammo']==180 and ticks[-1]['ammo']<180
 report={'source_movie_sha256':manifest['movie_sha256'],'core_dll_sha256':manifest['core_dll_sha256'],
  'source_snapshots_sha256':manifest['capture_files']['snapshots.zip'],'source_trace_sha256':manifest['capture_files']['hunt.tsv'],
  'unchanged_prefix_frames':prefix//4096,'fire_ticks':[int(r['tick']) for r in rows if r['kind']=='fire'],'input_ticks':[[int(r['tick']),int(r['A'])&127] for r in rows if r['kind']=='input'],'seed':{'basic':basic.hex(),'timer':timer,'state':zero[0x9d:0xa3].hex()},
  'range_calls':calls,'ticks':ticks,'exit':exits[0],
  'duration_cycles':int(exits[0]['cycles'])-ticks[0]['cycles'],
  'duration_video_frames':int(exits[0]['frame'])-ticks[0]['frame'],
  'scope':('Original no-ammunition hunt, full2500-tick expiry' if args.capture=='hunt' else 'Original armed hunt:180 bullets,29 shots,one kill and raw138 meat')}
 (ROOT/('tests/fixtures/hunt_original.json' if args.capture=='hunt' else 'tests/fixtures/hunt_armed_original.json' if args.capture=='hunt-armed' else 'tests/fixtures/hunt_moving_original.json')).write_text(json.dumps(report,indent=2)+'\n')
 print('Original hunt:',len(ticks),'ticks,',len(calls),'RNG calls,',report['duration_video_frames'],'video frames; source timer',timer)
if __name__=='__main__':main()
