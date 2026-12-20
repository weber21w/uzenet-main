#!/usr/bin/env python3
"""Stage Instructions/name-card release with its matching local validation."""
import hashlib,json,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
SHA='c2fb19be293d0c82d66b517da43c3e8db8c3a44a949c297340d863cf863b9bac'
def main():
 stage=ROOT/'default/release-build7';public=stage/'public';public.mkdir(parents=True,exist_ok=True)
 blob=(ROOT/'default/Uze8Ball.uze').read_bytes();assert hashlib.sha256(blob).hexdigest()==SHA and len(blob)==61992
 (public/'UZE8BALL.UZE').write_bytes(blob)
 for source,target in [('units','unit-validation'),('title','title-validation'),('mouse','mouse-validation'),('named_pair','named-pair-validation'),('default_pair','default-pair-validation'),('video','video-analysis')]:
  src=ROOT/f'docs/validation/iteration56_{source}.json';data=json.loads(src.read_text())
  if isinstance(data,dict):assert data['passed'] and data['rom_sha256']==SHA
  else:
   assert all(x['passed'] for x in data)
   for entry in data:entry['video']='instructions.mp4'
  (public/f'{target}.json').write_text(json.dumps(data,indent=2)+'\n')
 for source,target in [('title','title'),('rules','instructions-rules'),('joypad','instructions-joypad'),('mouse','instructions-mouse'),('prematch','prematch'),('defaults','default-names')]:
  shutil.copyfile(ROOT/f'docs/previews/iteration56_{source}.png',public/f'{target}.png')
 shutil.copyfile(ROOT/'default/instructions-title-final/instructions.MP4',public/'instructions.mp4')
 description='SPI RAM bitmap 8-ball with Instructions pages, saved Uzenet player names before online play, and joypad/Hyperkin-compatible mouse/SuperMouse support. Requires 128 KiB SPI RAM.'
 notes=('Build 7 adds six Instructions pages and removes repeated control prompts from gameplay. After Uzenet matchmaking, both saved player names appear in global P1/P2 order, with YOU marking the local seat. Names use the uppercase font and up to 20 display bytes; missing profiles use PLAYER 1/2. Both consoles display the card before a shared start barrier. English remains available through Select/right-click, with sidespin, topspin and backspin. Includes the existing mouse/SuperMouse controls, practice and exact retries, table polish, called pockets, sound and race scoring. Host gameplay, bitmap and protocol checks passed. Two independent local TLS paired-emulator fixtures verified saved/default names, the synchronized intro, cue placement, a break and return to title. Joypad and mouse Instructions tests passed; 124 recorded page-transition fields passed visual stability checks. This build has not had a fresh full WAN match or physical hardware validation. Copy only UZE8BALL.UZE to SD; all runtime assets and the dependency manifest are embedded. Requires 128 KiB SPI RAM and matching release/race settings on both consoles.')
 details=(ROOT/'docs/ITERATION56_INSTRUCTIONS_AND_NAMES.md').read_text().replace('The published build 6 remains unchanged.','Build 6 remains archived; build 7 contains this update.')
 (public/'README.txt').write_text('Uze8Ball build 7\n\n'+notes+'\n\nINSTALL: Copy only UZE8BALL.UZE to SD.\n\nENGLISH: Select or right-click opens SPIN. D-pad/mouse left/right applies sidespin; up/down applies top/backspin. Y/left-click shoots.\n\n'+details)
 validation=dict(passed=True,rom_sha256=SHA,local_paired_emulators=True,controller_only=True,state_writes=0,live_uzenet_retested=False,hardware_tested=False,evidence=['unit-validation.json','named-pair-validation.json','default-pair-validation.json','title-validation.json','mouse-validation.json','video-analysis.json'])
 (public/'validation.json').write_text(json.dumps(validation,indent=2)+'\n')
 card=f'''  <section class="card pageCard" id="uze8ball">
    <h2>Uze8Ball</h2>
    <p>Uzebox &middot; 2026-12-15 build 7 &middot; 60.54 KiB &middot; Local and online two-player</p>
    <p><strong>Requires 128 KiB SPI RAM.</strong> Called-pocket 8-ball with joypad, Hyperkin-compatible mouse and SuperMouse input, spin, jumping, practice, exact shot retries and race scoring.</p>
    <p>New Instructions pages cover rules and controls, with fewer prompts during play. Online matches show both saved Uzenet names before a synchronized start. P1/P2 follow the assigned seats, and YOU identifies your seat.</p>
    <p><img src="/downloads/uze8ball-build7/prematch.png" width="768" alt="Pre-match card displaying test player names" style="max-width:100%;height:auto;image-rendering:pixelated"></p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/@ROM_ID@/download" download="UZE8BALL.UZE">Download UZE8BALL.UZE</a></div>
    <p>Copy only <code>UZE8BALL.UZE</code> to SD. All runtime assets are embedded. Both consoles need the same release and race setting. Configure current UART-v4 Uzenet firmware with UNTool.</p>
    <p>For English, press Select or right-click to enter SPIN. Left/right adds sidespin; up/down adds topspin/backspin. Shoot with Y or left-click. The title's Instructions option explains joypad, mouse and practice controls.</p>
    <p>Host tests and two independent local TLS paired-emulator fixtures passed, including saved/default names, the synchronized intro and gameplay. All 124 recorded Instructions fields passed stability checks. No fresh full WAN match or physical hardware test was performed for this update.</p>
    <p class="hint releaseHash">Build 7 SHA-256: <code>{SHA}</code></p>
    <div class="downloadLinks"><a class="textLink" href="/downloads/uze8ball-build7/README.txt">Instructions and release notes</a><a class="textLink" href="/downloads/uze8ball-build7/SHA256SUMS.txt">Checksums</a><a class="textLink" href="/downloads/uze8ball-build7/validation.json">Validation</a><a class="textLink" href="/downloads/uze8ball-build7/instructions.mp4">Instructions capture</a><a class="textLink" href="/downloads/uze8ball-build7/title.png">Title screen</a></div>
  </section>
'''
 (stage/'card.html').write_text(card)
 hashes={f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(public.iterdir())if f.name!='SHA256SUMS.txt'}
 (public/'SHA256SUMS.txt').write_text(''.join(f'{sha}  {name}\n'for name,sha in hashes.items()))
 hashes['SHA256SUMS.txt']=hashlib.sha256((public/'SHA256SUMS.txt').read_bytes()).hexdigest()
 manifest=dict(room_rom_id='UZE8BALL',build=7,title='Uze8Ball',version='2026-12-15 Instructions and names / build 7',file_name='UZE8BALL.UZE',directory='uze8ball-build7',sha256=SHA,file_size=len(blob),files=hashes,description=description,release_notes=notes)
 (stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');shutil.copyfile(ROOT/'tools/publish_build7.py',stage/'publish_build7.py')
 print(json.dumps(dict(build=7,sha256=SHA,public_assets=len(hashes),bytes=len(blob))))
if __name__=='__main__':main()
