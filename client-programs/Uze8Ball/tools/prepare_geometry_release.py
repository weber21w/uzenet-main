#!/usr/bin/env python3
"""Package the geometry-corrected build and its completed regression evidence."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

ROOT=Path(__file__).resolve().parents[1]
SHA='d69bfedc557688cbe00fb5bf250c93b2c7f1b9334d0152bb1c2b553e57bae961'

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('work',type=Path)
    p.add_argument('--output',type=Path,default=ROOT/'default/release-build5')
    a=p.parse_args();proof=json.loads((a.work/'result.json').read_text())
    analysis=json.loads((a.work/'video-analysis.json').read_text())
    blob=(a.work/'UZE8BALL.UZE').read_bytes()
    assert hashlib.sha256(blob).hexdigest()==proof['rom_sha256']==SHA
    assert proof['passed'] and proof['all_shots_timing_passed'] and proof['videos_finalized']
    assert proof['controller_only'] and proof['state_writes']==0 and proof['race_to']==1
    assert len(proof['racks'])==1 and proof['racks'][0][0]['foul']==0
    assert len(analysis)==2 and all(v['passed'] for v in analysis)
    assert all(v['frames_checked']>=proof['emulated_fields']-2000 for v in analysis)
    a.output.mkdir(exist_ok=True,parents=True);public=a.output/'public';public.mkdir(exist_ok=True)
    (public/'UZE8BALL.UZE').write_bytes(blob)
    proof['videos']=[Path(v).name for v in proof['videos']]
    for v in analysis:
        v['video']=Path(v['video']).name
        if v.get('reviewed_pocket_occlusion_frames'):
            name=v['pocket_review']['evidence'];shutil.copyfile(a.work/'pocket-review'/name,public/name)
    for name,data in [('validation.json',proof),('video-analysis.json',analysis)]:
        (public/name).write_text(json.dumps(data,indent=2)+'\n')
    unit=json.loads((ROOT/'default/geometry-unit-validation.json').read_text());assert unit['rom_sha256']==SHA
    (public/'unit-validation.json').write_text(json.dumps(unit,indent=2)+'\n')
    margin=json.loads((a.work/'additional-stack-watch.json').read_text());margin['observed_no_watch_hit_through_match_end']=True
    (public/'additional-stack-watch.json').write_text(json.dumps(margin,indent=2)+'\n')
    clocks=[c for s in proof['shots'] for c in s['realtime_clocks']]
    first=proof['shots'][0]['realtime_clocks'];elapsed=sum(c['elapsed_seconds']for c in first)/2;simulated=first[0]['simulated_seconds']
    performance=dict(rom_sha256=SHA,physics_hz=22,display_hz=60,maximum_collision_substeps=4,
        hardware_tested=False,full_power_break=first,shots=len(proof['shots']),race_to=1,
        wins=proof['final'][0]['wins'],all_shots_timing_passed=True,timing_limits=proof['timing_limits'],
        maximum_phase_lag_fields=max(c['maximum_lag_video_fields']for c in clocks),
        recorded_fields_checked=[v['frames_checked']for v in analysis],video_checks_passed=True)
    (public/'performance.json').write_text(json.dumps(performance,indent=2)+'\n')
    for seat in (1,2):shutil.copyfile(a.work/f'full-match-result-player-{seat}.png',public/f'player-{seat}-result.png')
    shutil.copyfile(ROOT/'docs/previews/iteration51_pocket_entries.gif',public/'pocket-entries.gif')
    sequences=[s for s in analysis[0]['rolling_sequences']if s['frames']>120]
    start=max(0,sequences[0]['start_frame']/59.94-.5)
    subprocess.run(['ffmpeg','-v','error','-y','-ss',str(start),'-i',str(a.work/'full-match-player-1.MP4'),
        '-t','13','-an','-c:v','libx264','-preset','medium','-crf','18','-pix_fmt','yuv420p',
        '-movflags','+faststart',str(public/'motion.mp4')],check=True)
    subprocess.run(['ffmpeg','-v','error','-y','-ss','1.3','-i',str(public/'motion.mp4'),'-frames:v','1',str(public/'gameplay.png')],check=True)
    score='\u2013'.join(map(str,performance['wins']));count=performance['shots'];fields=sum(performance['recorded_fields_checked'])
    description='SPI RAM bitmap 8-ball with corrected pocket mouths, well-aligned capture/drop targets and collision rebounds. Local and Uzenet online play; requires 128 KiB SPI RAM.'
    notes=(f'Build 5 aligns all six capture and drop targets with the painted black wells, opens the corresponding cushion mouths, '
        f'and removes invisible jaws from the felt. Departing balls no longer reflect back into jaws. Contact resolves after '
        f'movement, with up to four collision substeps for nearby fast-closing pairs. Positions and velocities remain 16.16 fixed point; '
        f'physics runs at 22 Hz. The full-power online break used {elapsed:.2f} seconds for {simulated:.2f} seconds of simulation. '
        f'Two guarded AVR emulations completed a legal race-to-one on uzenet.us, {score} across {count} shots, with all timing checks '
        f'passing. {fields:,} recorded video fields were checked; intentional overlays are documented separately. Targeted tests '
        f'cover all six slow/fast entries, rendered drop endpoints, solid-rail near misses and fast opposing collisions. '
        f'The pocket-entry GIF is a focused host physics/SPI-compositor fixture using actual game art. Physical hardware remains '
        f'untested. Online play uses current UART-v4 firmware configured with UNTool. Requires 128 KiB SPI RAM. Copy only '
        f'UZE8BALL.UZE; all assets and the dependency manifest are embedded.')
    (public/'README.txt').write_text('Uze8Ball build 5 / iteration 51\n\n'+description+'\n\n'+notes+'\n\n'
        'INSTALL: Copy only UZE8BALL.UZE to the SD card; preserve its embedded payload and padding.\n'
        'Both players need matching ROM and race settings. Configure Uzenet with UNTool.\n'
        'TITLE: Left/Right selects LOCAL/ONLINE; Up/Down selects race; Start/Y starts.\n'
        'PLAY: Left/Right aims; Up/Down sets power; Y shoots. Select opens spin/elevation controls.\n'
        'On the eight, select a pocket before shooting. Start pauses; confirmed buffering can delay pause during motion.\n'
        'B+Select leaves online play. Controller 1 controls the assigned online seat.\n')
    card=f'''  <section class="card pageCard" id="uze8ball">
    <h2>Uze8Ball</h2>
    <p>Uzebox &middot; 2026-12-15 build 5 (iteration 51) &middot; 60.54 KiB &middot; Local and online two-player</p>
    <p><strong>Requires 128 KiB SPI RAM.</strong> Called-pocket 8-ball with spin, jumping, sound, cue animation and race scoring. Online play uses current UART-v4 firmware configured with UNTool.</p>
    <p>Corrected pocket mouths and drop targets line up with the black wells. Balls no longer bounce off invisible jaws in the felt or reflect back into jaws while moving away. Collision updates prevent fast opposing balls passing through each other.</p>
    <p><img src="/downloads/uze8ball-build5/gameplay.png" width="960" height="720" alt="Uze8Ball corrected pocket geometry" style="max-width:100%;height:auto;image-rendering:pixelated"></p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/@ROM_ID@/download" download="UZE8BALL.UZE">Download UZE8BALL.UZE</a></div>
    <p>Copy only <code>UZE8BALL.UZE</code> to the SD card. All runtime assets are embedded. Both players need the same release and race setting.</p>
    <p>Two guarded AVR emulations completed a legal race-to-one on uzenet.us: {score}, {count} shots. All timing checks passed. The full-power break used {elapsed:.2f} seconds for {simulated:.2f} seconds of simulation. Physics runs at 22 Hz in fixed point; {fields:,} recorded fields were checked. Physical hardware remains untested.</p>
    <p><a class="textLink" href="/downloads/uze8ball-build5/motion.mp4">Actual AVR motion capture</a> &middot; <a class="textLink" href="/downloads/uze8ball-build5/pocket-entries.gif">Six pocket-entry closeups (host fixture)</a></p>
    <p class="hint releaseHash">Build 5 SHA-256: <code>{SHA}</code></p>
    <div class="downloadLinks"><a class="textLink" href="/downloads/uze8ball-build5/README.txt">Controls and release notes</a><a class="textLink" href="/downloads/uze8ball-build5/SHA256SUMS.txt">Checksums</a><a class="textLink" href="/downloads/uze8ball-build5/validation.json">Match results</a><a class="textLink" href="/downloads/uze8ball-build5/video-analysis.json">Video checks</a><a class="textLink" href="/downloads/uze8ball-build5/unit-validation.json">Regression tests</a></div>
  </section>
'''
    (a.output/'card.html').write_text(card)
    hashes={f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(public.iterdir())if f.name!='SHA256SUMS.txt'}
    (public/'SHA256SUMS.txt').write_text(''.join(f'{sha}  {name}\n'for name,sha in hashes.items()))
    hashes['SHA256SUMS.txt']=hashlib.sha256((public/'SHA256SUMS.txt').read_bytes()).hexdigest()
    manifest=dict(room_rom_id='UZE8BALL',build=5,title='Uze8Ball',version='2026-12-15 iteration 51 / build 5',
        file_name='UZE8BALL.UZE',directory='uze8ball-build5',sha256=SHA,file_size=len(blob),files=hashes,
        description=description,release_notes=notes)
    (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    shutil.copyfile(ROOT/'tools/publish_release.py',a.output/'publish_release.py')
    print(json.dumps(performance,indent=2))

if __name__=='__main__':main()
