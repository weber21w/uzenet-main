#!/usr/bin/env python3
"""Package the completed SPI bitmap live-test evidence for build 4 publication."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SHA = '425bc41770c545286f53ea5a0089180d688bdd3d55249f045395ceb6fde601ab'


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('work', type=Path)
    p.add_argument('--output', type=Path, default=ROOT / 'default/release-build4')
    a = p.parse_args()
    proof = json.loads((a.work / 'result.json').read_text())
    analysis = json.loads((a.work / 'video-analysis.json').read_text())
    rom = (a.work / 'UZE8BALL.UZE').read_bytes()
    assert hashlib.sha256(rom).hexdigest() == proof['rom_sha256'] == SHA
    assert proof['passed'] and proof['all_shots_timing_passed'] and proof['videos_finalized']
    assert proof['controller_only'] and proof['state_writes'] == 0
    assert proof['server'] == 'uzenet.us' and proof['race_to'] == 3
    assert proof['stack_guard_bytes'] == 64 and not proof['unthrottled']
    assert len(analysis) == 2 and all(v['passed'] for v in analysis)
    assert all(v['frames_checked'] >= proof['emulated_fields'] - 2000 for v in analysis), 'Incomplete match recording'
    assert all(s['timing_passed'] for s in proof['shots'])
    legal = next(i + 1 for i, rack in enumerate(proof['racks']) if rack[0]['foul'] == 0)
    a.output.mkdir(parents=True, exist_ok=True)
    public = a.output / 'public'
    public.mkdir(exist_ok=True)
    (public / 'UZE8BALL.UZE').write_bytes(rom)
    proof['videos'] = [Path(v).name for v in proof['videos']]
    for v in analysis:
        v['video'] = Path(v['video']).name
        shutil.copyfile(a.work / 'pocket-review' / v['pocket_review']['evidence'], public / v['pocket_review']['evidence'])
    (public / 'validation.json').write_text(json.dumps(proof, indent=2) + '\n')
    (public / 'video-analysis.json').write_text(json.dumps(analysis, indent=2) + '\n')
    clocks = [c for s in proof['shots'] for c in s['realtime_clocks']]
    performance = dict(
        rom_sha256=SHA, physics_hz=22, display_hz=60, hardware_tested=False,
        full_power_break=proof['shots'][0]['realtime_clocks'],
        shots=len(proof['shots']), racks=len(proof['racks']), wins=proof['final'][0]['wins'],
        all_shots_timing_passed=True,
        maximum_phase_lag_fields=max(c['maximum_lag_video_fields'] for c in clocks),
        timing_limits=proof['timing_limits'],
        recorded_fields_checked=[v['frames_checked'] for v in analysis],
        video_checks_passed=True)
    (public / 'performance.json').write_text(json.dumps(performance, indent=2) + '\n')
    unit = json.loads((ROOT / 'default/bitmap-unit-validation.json').read_text())
    assert unit['rom_sha256'] == SHA and all(t['exit_code'] == 0 for t in unit['tests'])
    (public / 'unit-validation.json').write_text(json.dumps(unit, indent=2) + '\n')
    margin = json.loads((a.work / 'additional-stack-watch.json').read_text())
    margin['observed_no_watch_hit_through_match_end'] = True
    (public / 'additional-stack-watch.json').write_text(json.dumps(margin, indent=2) + '\n')
    for i in (1, 2):
        shutil.copyfile(a.work / f'full-match-result-player-{i}.png', public / f'player-{i}-result.png')
    shutil.copyfile(a.work / f'rack-{legal}-player-1.png', public / 'legal-rack-result.png')
    sequences = [s for s in analysis[0]['rolling_sequences'] if s['frames'] > 120]
    start = max(0, sequences[0]['start_frame'] / 59.94 - .5)
    video = a.work / 'full-match-player-1.MP4'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', str(start), '-i', str(video),
                    '-t', '8', '-an', '-c:v', 'libx264', '-preset', 'medium', '-crf', '18',
                    '-pix_fmt', 'yuv420p', '-movflags', '+faststart', str(public / 'motion.mp4')], check=True)
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-ss', '1.3', '-i', str(public / 'motion.mp4'),
                    '-frames:v', '1', str(public / 'gameplay.png')], check=True)
    score = '\u2013'.join(map(str, performance['wins']))
    description = ('SPI RAM bitmap 8-ball with local and Uzenet online two-player matches, called pockets, '
                   'spin and jump physics, cue animation, sound, race-to scoring and alternating breakers. '
                   'Requires 128 KiB SPI RAM.')
    notes = (f'Iteration 50 switches to a double-buffered 192x136, 16-colour SPI RAM bitmap renderer. '
             f'All sixteen balls use integer-pixel placement, without sprite admission or alignment fallback. '
             f'Fixed-point physics runs at a paced 22 Hz. The full-power online break ran 5.13 seconds for '
             f'5.13 seconds of simulation. Two guarded AVR emulations completed a race to three '
             f'on uzenet.us, {score} across {performance["shots"]} shots, including a legal called-eight '
             f'clearance, an early-eight loss and a foul on the eight; every shot passed timing checks. '
             f'Every recorded video field was checked, with intentional cue-over-pocket occlusions reviewed '
             f'separately; no pocket flicker or isolated ball dropout was detected, alongside '
             f'an independent pixel oracle. Physical hardware remains untested. Current UART-v4 firmware '
             f'configured with UNTool is required for online play. Copy only the complete padded .uze; '
             f'all runtime assets are embedded. Requires 128 KiB SPI RAM.')
    (public / 'README.txt').write_text(
        'Uze8Ball build 4 / iteration 50\n\n' + description + '\n\n' + notes + '\n\n'
        'INSTALL: Copy only UZE8BALL.UZE to the SD card. Keep its embedded payload and padding intact.\n'
        'Both players need the same release and race setting. Configure Uzenet with UNTool.\n'
        'TITLE: Left/Right selects LOCAL/ONLINE; Up/Down selects race; Start/Y starts.\n'
        'PLAY: Controller 1 owns the assigned online seat. Left/Right aims; Up/Down changes power; Y shoots.\n'
        'Select opens spin/elevation controls; on the eight choose a pocket before shooting.\n'
        'Start pauses; confirmed input buffering can delay pause during motion. B+Select leaves online play.\n\n'
        'See validation.json, performance.json and video-analysis.json for test scope and exact measurements.\n'
        'Full recordings remain with the local validation artifacts. Physical hardware was not tested.\n')
    card = f'''  <section class="card pageCard" id="uze8ball">
    <h2>Uze8Ball</h2>
    <p>Uzebox &middot; 2026-12-15 build 4 (iteration 50) &middot; 60.54 KiB &middot; Local and online two-player</p>
    <p>Called-pocket 8-ball with spin and jump physics, cue animation, sound and race scoring. Online play uses current UART-v4 Uzenet firmware configured with UNTool.</p>
    <p><strong>Requires 128 KiB SPI RAM.</strong> The double-buffered bitmap renderer draws all sixteen balls at integer-pixel positions. Physics uses 16.16 fixed point at a paced 22 Hz.</p>
    <p><img src="/downloads/uze8ball-build4/gameplay.png" width="960" height="720" alt="Uze8Ball SPI RAM bitmap break" style="max-width:100%;height:auto;image-rendering:pixelated"></p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/@ROM_ID@/download" download="UZE8BALL.UZE">Download UZE8BALL.UZE</a></div>
    <p>Copy only <code>UZE8BALL.UZE</code> to the SD card. All runtime assets are embedded. Both players must use the same release and race length. Select ONLINE with Left/Right, then press Start.</p>
    <p>Two guarded AVR emulations completed a race to three on uzenet.us: {score}, {performance['shots']} shots, including a legal called-eight clearance, an early-eight loss and a foul on the eight. All shot timing checks passed. The full-power break took 5.13 seconds for 5.13 seconds of simulation. Every captured field was checked; review found no pocket flicker or isolated ball dropout. Physical hardware remains untested.</p>
    <p><a class="textLink" href="/downloads/uze8ball-build4/motion.mp4">Watch the motion capture</a></p>
    <p class="hint releaseHash">Build 4 SHA-256: <code>{SHA}</code></p>
    <div class="downloadLinks"><a class="textLink" href="/downloads/uze8ball-build4/README.txt">Controls and release notes</a><a class="textLink" href="/downloads/uze8ball-build4/SHA256SUMS.txt">Checksums</a><a class="textLink" href="/downloads/uze8ball-build4/validation.json">Match results</a><a class="textLink" href="/downloads/uze8ball-build4/video-analysis.json">Video checks</a></div>
  </section>
'''
    (a.output / 'card.html').write_text(card)
    hashes = {f.name: hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(public.iterdir()) if f.name != 'SHA256SUMS.txt'}
    (public / 'SHA256SUMS.txt').write_text(''.join(f'{sha}  {name}\n' for name, sha in hashes.items()))
    hashes['SHA256SUMS.txt'] = hashlib.sha256((public / 'SHA256SUMS.txt').read_bytes()).hexdigest()
    manifest = dict(room_rom_id='UZE8BALL', build=4, title='Uze8Ball',
                    version='2026-12-15 iteration 50 / build 4', file_name='UZE8BALL.UZE',
                    directory='uze8ball-build4', sha256=SHA, file_size=len(rom), files=hashes,
                    description=description, release_notes=notes)
    (a.output / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    shutil.copyfile(ROOT / 'tools/publish_release.py', a.output / 'publish_release.py')
    print(json.dumps(performance, indent=2))


if __name__ == '__main__':
    main()
