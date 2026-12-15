#!/usr/bin/env python3
"""Prepare immutable public downloads after tests; does not deploy anything."""
from pathlib import Path
import hashlib
import json
import shutil
import tarfile

root=Path(__file__).resolve().parents[1]
meta=json.loads((root/'official-rom.json').read_text())
out=root/'build'/('minigolf-'+str(meta['build']))
out.mkdir(exist_ok=False)
rom=root/'build/MINIGOLF.UZE';sha=hashlib.sha256(rom.read_bytes()).hexdigest()
validation=json.loads((root/'validation.json').read_text())
assert validation['rom_sha256']==sha and validation['passed']
shutil.copy2(rom,out/rom.name)
shutil.copy2(root/'README.md',out/'README.txt')
shutil.copy2(root/'validation.json',out/'validation.json')
if (root/'build/local-play.bmp').exists():
    from PIL import Image
    Image.open(root/'build/local-play.bmp').save(out/'gameplay.png')
for name in ('matchup','turn-banner','watching-power','chat-panel'):
    if (root/'build'/(name+'.png')).exists():shutil.copy2(root/'build'/(name+'.png'),out/(name+'.png'))
with tarfile.open(out/'source.tar.gz','w:gz') as archive:
    for path in sorted(root.rglob('*')):
        relative=path.relative_to(root)
        if not path.is_file() or relative.parts[0] in ('build','.git','.agents','.aws','.codex'):continue
        if '__pycache__' in relative.parts or (relative.parts[0]=='default' and path.name!='Makefile'):continue
        archive.add(path,arcname='MiniGolf/'+str(relative),recursive=False)
prefix='/downloads/minigolf-'+str(meta['build'])+'/'
card=f'''  <section class="card pageCard" id="minigolf">
    <h2>MiniGolf</h2>
    <p>Uzebox &middot; v{meta['version']} &middot; 2026-12-14 build {meta['build']} &middot; Solo, local two-player and Uzenet</p>
    <p>Nine holes with ghost-ball multiplayer, named matchups, turn banners and live opponent aiming. A native 6&times;8 character panel below the course shows scores, shot values and keyboard chat. Empty trailing text rows return CPU time to the game. Supports simultaneous joypad/SuperMouse input. Optimized byte-based drawing raises the emulator title benchmark from 15 to 60 redraws/sec and full-chat aiming from 30 to 60, with no added SRAM.</p>
    <div class="downloadActions"><a class="btn primary" href="{prefix}MINIGOLF.UZE" download="MINIGOLF.UZE">Download MINIGOLF.UZE</a></div>
    <p>Copy only <code>MINIGOLF.UZE</code> to your SD card. All runtime data is embedded. No external SPI RAM is required. Online play requires provisioned custom UART-v4 Uzenet firmware and the same game build on both consoles.</p>
    <p>Two actual AVR emulators passed player-profile names, native font/banner pixels, the ready gate, B cancellation/rejoin, live aiming/power, keyboard-wire chat during shots, shot/score agreement and nine fixture holes. Raster profiling checks line cadence and zero text-renderer calls with a hidden panel. Physical hardware and public Internet gameplay remain unqualified.</p>
    <p class="hint releaseHash">SHA-256: <code>{sha}</code></p>
    <div class="downloadLinks"><a class="textLink" href="{prefix}README.txt">Controls and release notes</a><a class="textLink" href="{prefix}SHA256SUMS.txt">Checksums</a><a class="textLink" href="{prefix}source.tar.gz">Build sources</a><a class="textLink" href="{prefix}validation.json">Test results</a></div>
  </section>
'''
(out/'rom-card.html').write_text(card)
picture='<p><img src="gameplay.png" alt="MiniGolf local two-player gameplay" style="max-width:100%;image-rendering:pixelated"></p>' if (out/'gameplay.png').exists() else ''
for name,label in [('matchup','Matchup with emulator test profile names'),('turn-banner','Named turn banner'),('watching-power','Opponent power selection viewed by the spectator'),('chat-panel','Native text HUD and keyboard chat with emulator test profile names')]:
    if (out/(name+'.png')).exists():picture+='<figure><img src="'+name+'.png" alt="'+label+'" style="max-width:100%;image-rendering:pixelated"><figcaption>'+label+'</figcaption></figure>'
(out/'index.html').write_text('<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>MiniGolf - UzeNet</title><link rel="stylesheet" href="/app.css"><main class="narrow wide">'+card+picture+'</main></html>')
files=[p for p in sorted(out.iterdir()) if p.is_file()]
(out/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in files))
print(out)
