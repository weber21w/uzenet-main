#!/usr/bin/env python3
"""Stage the tested single-file mouse/title release and its public evidence."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
ROOT=Path(__file__).resolve().parents[1]
SHA='4830782f650be8837711522de3e98d27a7cdca5f08163b0648b753b37c382279'
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('work',type=Path);p.add_argument('--output',type=Path,default=ROOT/'default/release-build6');a=p.parse_args()
 proof=json.loads((a.work/'result.json').read_text());analysis=json.loads((a.work/'video-analysis.json').read_text())
 assert proof['passed'] and proof['all_shots_timing_passed'] and proof['videos_finalized']
 assert proof['rom_sha256']==SHA and proof['race_to']==1 and proof['controller_only'] and proof['state_writes']==0
 assert len(analysis)==2 and all(v['passed']for v in analysis)
 blob=(a.work/'UZE8BALL.UZE').read_bytes();assert hashlib.sha256(blob).hexdigest()==SHA and len(blob)==61992
 a.output.mkdir(parents=True,exist_ok=True);public=a.output/'public';public.mkdir(exist_ok=True)
 (public/'UZE8BALL.UZE').write_bytes(blob)
 proof['videos']=[Path(v).name for v in proof['videos']]
 for v in analysis:
  v['video']=Path(v['video']).name
  if v.get('reviewed_pocket_occlusion_frames'):shutil.copyfile(a.work/'pocket-review'/v['pocket_review']['evidence'],public/v['pocket_review']['evidence'])
 for name,data in [('validation.json',proof),('video-analysis.json',analysis)]:
  (public/name).write_text(json.dumps(data,indent=2)+'\n')
 for source,target in [('units','unit-validation'),('mouse','mouse-validation'),('title','title-validation'),('local_match','local-match-validation'),('break','local-break-validation'),('video','local-video-analysis')]:
  shutil.copyfile(ROOT/f'docs/validation/iteration55_{source}.json',public/f'{target}.json')
 # Make public receipts portable; private test configuration is never staged.
 local_break=json.loads((public/'local-break-validation.json').read_text());local_break['rom']='UZE8BALL.UZE'
 (public/'local-break-validation.json').write_text(json.dumps(local_break,indent=2)+'\n')
 local_video=json.loads((public/'local-video-analysis.json').read_text())
 for entry in local_video:entry['video']='local-break.mp4'
 (public/'local-video-analysis.json').write_text(json.dumps(local_video,indent=2)+'\n')
 shutil.copyfile(ROOT/'default/mouse-break-final/break.mp4',public/'local-break.mp4')
 for source,target in [('title','title'),('controls','controls'),('practice_options','practice-options'),('player_two','gameplay')]:
  shutil.copyfile(ROOT/f'docs/previews/iteration55_{source}.png',public/f'{target}.png')
 shutil.copyfile(a.work/'pocket-review/player1-field16492.png',public/'player1-field16492.png')
 for seat in (1,2):shutil.copyfile(a.work/f'full-match-result-player-{seat}.png',public/f'player-{seat}-result.png')
 first=proof['shots'][0]['realtime_clocks'];clocks=[c for s in proof['shots']for c in s['realtime_clocks']]
 score='–'.join(map(str,proof['final'][0]['wins']));shots=len(proof['shots'])
 performance=dict(rom_sha256=SHA,physics_hz=22,display_hz=60,hardware_tested=False,race_to=1,score=proof['final'][0]['wins'],shots=shots,all_shots_timing_passed=True,full_power_break=first,maximum_phase_lag_fields=max(c['maximum_lag_video_fields']for c in clocks),recorded_fields_checked=[v['frames_checked']for v in analysis])
 (public/'performance.json').write_text(json.dumps(performance,indent=2)+'\n')
 description='SPI RAM bitmap 8-ball with title options, Hyperkin-compatible mice, SuperMouse and joypad input; local and Uzenet online play. Requires 128 KiB SPI RAM.'
 notes=(f'Build 6 adds a title menu for local/online matches, practice, race length and controls. Single-player sessions combine both ports; local two-player play assigns port 1 to P1 and port 2 to P2. Joypads and mice work together; SuperMouse NES buttons remain active. Mouse X gives quarter-degree aim, Y sets power, left shoots/confirms, right selects spin/elevation and both buttons pause. Mouse-only practice has next/hide/clear/aim options. Includes clearer solids/stripes, walnut table art, improved HUD and sounds, exact practice retries and quick rematches. Two current-firmware AVR emulations completed a legal live race-to-one on uzenet.us, {score} in {shots} shots. All shot timing checks passed. Physical Hyperkin/SuperMouse hardware remains untested. Uses current UART-v4 ordinary Room four-byte input support. Requires 128 KiB SPI RAM. Copy only UZE8BALL.UZE; all runtime assets and the dependency manifest are embedded.')
 controls=(ROOT/'docs/ITERATION55_TITLE_AND_MOUSE.md').read_text()
 (public/'README.txt').write_text('Uze8Ball build 6\n\n'+notes+'\n\nINSTALL: Copy only UZE8BALL.UZE to the SD card. Both peers need matching release and race settings.\n\n'+controls)
 # This optional clip is evidence, never a cartridge dependency.
 sequences=[s for s in analysis[0]['rolling_sequences']if s['frames']>120]
 start=max(0,sequences[0]['start_frame']/59.94-.5)if sequences else 0
 subprocess.run(['ffmpeg','-v','error','-y','-ss',str(start),'-i',str(a.work/'full-match-player-1.MP4'),'-t','13','-an','-c:v','libx264','-preset','medium','-crf','18','-pix_fmt','yuv420p','-movflags','+faststart',str(public/'motion.mp4')],check=True)
 card=f'''  <section class="card pageCard" id="uze8ball">
    <h2>Uze8Ball</h2>
    <p>Uzebox &middot; 2026-12-15 build 6 &middot; 60.54 KiB &middot; Local and online two-player</p>
    <p><strong>Requires 128 KiB SPI RAM.</strong> Called-pocket 8-ball with a title menu, local/online matches, practice and race options. Includes finer aiming, clear solids/stripes, walnut table graphics, spin, jumping and sound.</p>
    <p><img src="/downloads/uze8ball-build6/title.png" width="960" alt="Uze8Ball title menu" style="max-width:100%;height:auto;image-rendering:pixelated"></p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/@ROM_ID@/download" download="UZE8BALL.UZE">Download UZE8BALL.UZE</a></div>
    <p>Copy only <code>UZE8BALL.UZE</code> to the SD card. All runtime assets are embedded. Both players need the same release and race setting. Configure current UART-v4 Uzenet firmware with UNTool.</p>
    <p>Use a joypad, Hyperkin-compatible mouse, SuperMouse, or joypad and mouse together. Single-player sessions accept either port; local two-player play assigns port 1 to P1 and port 2 to P2. Move horizontally to aim, vertically for power; left-click shoots, right-click changes spin/elevation, both buttons pause. Right-click in the practice editor opens its options.</p>
    <p>Two guarded AVR emulations completed a legal live match on uzenet.us: {score} in {shots} shots. All timing checks and recorded-field video checks passed. Mouse serial-packet and simultaneous input tests passed. Physical mouse/controller hardware remains untested.</p>
    <p><a class="textLink" href="/downloads/uze8ball-build6/motion.mp4">Actual AVR motion capture</a> &middot; <a class="textLink" href="/downloads/uze8ball-build6/gameplay.png">Mouse gameplay</a></p>
    <p class="hint releaseHash">Build 6 SHA-256: <code>{SHA}</code></p>
    <div class="downloadLinks"><a class="textLink" href="/downloads/uze8ball-build6/README.txt">Controls and release notes</a><a class="textLink" href="/downloads/uze8ball-build6/SHA256SUMS.txt">Checksums</a><a class="textLink" href="/downloads/uze8ball-build6/validation.json">Live match results</a><a class="textLink" href="/downloads/uze8ball-build6/mouse-validation.json">Mouse checks</a><a class="textLink" href="/downloads/uze8ball-build6/video-analysis.json">Video checks</a></div>
  </section>
'''
 (a.output/'card.html').write_text(card)
 hashes={f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(public.iterdir())if f.name!='SHA256SUMS.txt'}
 (public/'SHA256SUMS.txt').write_text(''.join(f'{sha}  {name}\n'for name,sha in hashes.items()))
 hashes['SHA256SUMS.txt']=hashlib.sha256((public/'SHA256SUMS.txt').read_bytes()).hexdigest()
 manifest=dict(room_rom_id='UZE8BALL',build=6,title='Uze8Ball',version='2026-12-15 title and mouse / build 6',file_name='UZE8BALL.UZE',directory='uze8ball-build6',sha256=SHA,file_size=len(blob),files=hashes,description=description,release_notes=notes)
 (a.output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');shutil.copyfile(ROOT/'tools/publish_build6.py',a.output/'publish_build6.py')
 print(json.dumps(performance))
if __name__=='__main__':main()
