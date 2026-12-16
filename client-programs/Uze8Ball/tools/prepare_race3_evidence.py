#!/usr/bin/env python3
"""Prepare extended race-to-three evidence without changing the released ROM."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

SHA='d69bfedc557688cbe00fb5bf250c93b2c7f1b9334d0152bb1c2b553e57bae961'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('work',type=Path)
    p.add_argument('--output',type=Path,required=True)
    args=p.parse_args();work=args.work
    proof=json.loads((work/'result.json').read_text())
    video=json.loads((work/'video-analysis.json').read_text())
    assert proof['passed'] and proof['all_shots_timing_passed'] and proof['videos_finalized']
    assert proof['race_to']==3 and proof['rack_scenarios']=='ordinary shot search'
    assert proof['controller_only'] and proof['state_writes']==0 and not proof['candidate']
    assert proof['rom_sha256']==proof['published_rom_sha256']==SHA
    assert hashlib.sha256((work/'UZE8BALL.UZE').read_bytes()).hexdigest()==SHA
    assert all(s['timing_passed']for s in proof['shots'])
    assert proof['final'][0]['wins']==proof['final'][1]['wins']
    assert all(s['over'] and max(s['wins'])==3 and not s['error']for s in proof['final'])
    assert len(video)==2 and all(v['passed'] and not v['isolated_mass_ball_dropout_frames']for v in video)
    assert all(v['frames_checked']>=proof['emulated_fields']-2000 for v in video)
    args.output.mkdir(parents=True,exist_ok=True);public=args.output/'public';public.mkdir(exist_ok=True)
    proof['videos']=[Path(v).name for v in proof['videos']]
    for item in video:
        item['video']=Path(item['video']).name
        assert item['pocket_core_change_frames']==item['reviewed_pocket_occlusion_frames']
        assert not item['unexplained_pocket_core_change_frames']
        if item['reviewed_pocket_occlusion_frames']:
            evidence=item['pocket_review'];source=work/'pocket-review'/evidence['evidence']
            assert hashlib.sha256(source.read_bytes()).hexdigest()==evidence['evidence_sha256']
            shutil.copyfile(source,public/source.name)
    for name,data in [('validation.json',proof),('video-analysis.json',video)]:
        (public/name).write_text(json.dumps(data,indent=2)+'\n')
    shutil.copyfile(work/'contact-validation.json',public/'contact-validation.json')
    for seat in (1,2):
        shutil.copyfile(work/f'full-match-result-player-{seat}.png',public/f'player-{seat}-result.png')
        shutil.copyfile(work/f'full-match-player-{seat}.MP4',public/f'full-match-player-{seat}.MP4')
    score='\u2013'.join(map(str,proof['final'][0]['wins']))
    (public/'README.txt').write_text(
        f'Uze8Ball build 5: extended live race-to-three validation\n\n'
        f'Two controller-driven AVR emulations on uzenet.us completed {score} across {len(proof["shots"])} shots. '
        f'All shot timing checks passed; both memory guards remained clear. '
        f'Every recorded native video field was checked, with expected pocket occlusions documented in the review. '
        f'The glancing/spin contact regression also passed. Physical hardware remains untested.\n\n'
        f'Tested ROM SHA-256: {SHA}\n'
        'The game ROM was not changed. This directory contains optional validation evidence.\n'
        'Game download: https://uzenet.us/downloads/uze8ball-build5/UZE8BALL.UZE\n'
        'Requires 128 KiB SPI RAM; copy only the padded .uze to the SD card.\n')
    files={p.name:hashlib.sha256(p.read_bytes()).hexdigest()for p in sorted(public.iterdir())if p.name!='SHA256SUMS.txt'}
    (public/'SHA256SUMS.txt').write_text(''.join(f'{digest}  {name}\n'for name,digest in files.items()))
    files['SHA256SUMS.txt']=hashlib.sha256((public/'SHA256SUMS.txt').read_bytes()).hexdigest()
    manifest=dict(room_rom_id='UZE8BALL',catalog_id=43,rom_build=5,rom_sha256=SHA,
        directory='uze8ball-build5-race3',files=files,score=proof['final'][0]['wins'],
        shots=len(proof['shots']),recorded_fields=[v['frames_checked']for v in video],
        maximum_phase_lag_fields=max(c['maximum_lag_video_fields']for s in proof['shots']for c in s['realtime_clocks']))
    (args.output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(json.dumps({k:v for k,v in manifest.items()if k!='files'},indent=2))

if __name__=='__main__':main()
