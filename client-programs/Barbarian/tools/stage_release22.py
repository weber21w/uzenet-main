"""Stage the exact verified two-edition release; never rebuild its ROMs."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import zipfile

R = Path(__file__).resolve().parents[1]
S = R / 'build/publication-20261125-build22'
S.mkdir(exist_ok=True)
D = S / 'barbarian-build22'
assert not D.exists(), 'Release stages are immutable'
D.mkdir()
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
m = json.loads((R / 'default/release-manifest.json').read_text())
proof = R / m['verification_path']
assert sha(proof) == m['verification_sha256']
v = json.loads(proof.read_text())
assert v['passed'] and v['editions'] == m['editions']
for name, row in m['editions'].items():
    p = R / 'default' / row['filename']
    assert sha(p) == row['sha256'] and p.stat().st_size == row['bytes']
    assert p.read_bytes() == (R / 'default/editions' / name / row['filename']).read_bytes()
    assert hashlib.sha256(p.read_bytes()[61952:]).hexdigest() == row['payload_sha256']
    shutil.copy2(p, D / p.name)
for name, digest in v['sources'].items():
    assert sha(R / name) == digest, name
for name, row in v['reports'].items():
    assert sha(R / row['path']) == row['sha256'], name
shutil.copy2(proof, D / 'verification.json')

notes = '''Barbarian for Uzebox - build 22 - 25 November 2026

Choose ONE complete runtime file (or keep both on your SD card):
  BARBARIN.UZE: full blood and decapitation edition.
  BARBCENS.UZE: public-display edition, without blood or decapitation;
                fatal strikes use an intact-body knockout and cleanup.

Each file is 243,101 bytes. Copy the chosen .uze to the SD root and retain
its exact filename. Assets, all three music tracks and all 24 sound effects
are embedded using PackRom dependency= support; no separate data files.
Requires an SD card and 128 KiB SPI RAM. Both UzeNet players must use the
same edition and release. The editions have distinct compatibility hashes.

Changes since public build 21:
- Music scores now reside in SPI RAM, eliminating gameplay music SD reads.
- Continuous approximately 15.734 kHz audio, including during VSYNC.
- Restored neck-swing effects and laughter immediately on defeat.
- Corrected Amiga-derived attack/animation, round-clock, jump/roll, guard,
  contact reach, damage and scoring rules; retains the user's edited art.
- Optimized assembly renderer, music synthesis, audio buffering and SPI
  transfers. UART flow control is owned by video while service is active.
- Back/Quit pause works offline and with synchronized UzeNet play.
- Removed EEPROM code. Added the public-display edition.

Controls: D-pad moves; B or Y is the action button. Start opens Back/Quit.
Controller 1 Start+Select joins/leaves UzeNet. Both controllers can leave
the 30-second idle attract demonstration with any input.

Simulation: nominal 50 Hz with approximately 60 Hz video presentation.
Full/public flash: 61,070 / 58,452 bytes of 61,440. Static SRAM: 3,654 bytes.
SPI RAM reservations: 129,397 of 131,072 bytes. Embedded payload: 181,149.

Verification: packaged AVR/emulator checks cover both editions, contact
and animation fixtures, every effect, music with no gameplay SD reads or
underruns in the tested runs, sync/audio intervals, and paired UzeNet
pause/resume/cancel/disconnect. Verification reports distinguish isolated
original-Amiga routine probes from full-game coverage. Hardware listening
and oscilloscope tests have not been performed; full original-game fidelity,
global same-state clashes and public Internet match quality are not certified.

Source and frozen verification: source.zip (GPL-3.0 port sources).
The supplied original Amiga disk and Kickstart ROM are not redistributed.
Build from uzebox-master/demos/Barbarian/default:
  UZENET_DIR=/absolute/path/to/uzenet-master/custom-firmware make editions
Requires Python 3, make, AVR GCC/binutils/avr-libc and a native C++ compiler.
Build tools/packrom/packrom.cpp to uzebox-master/bin/packrom if needed.
The source tree retains historical documents; this README and release.json
describe the published files. Frozen ELF/symbol/listing files accompany them.
'''
(D / 'README.txt').write_text(notes)

section = '''  <section class="card pageCard" id="barbarian">
   <h2>Barbarian</h2>
   <p>Uzebox &middot; 2026-11-25 release &middot; 237.4 KiB per edition &middot; Requires 128 KiB SPI RAM</p>
   <p>Local and UzeNet sword fighting, with corrected Amiga-derived attack and animation timing, scrolling stages, three resident music tracks and all 24 sound effects. Music no longer streams from SD during gameplay.</p>
   <div class="downloadActions"><a class="btn primary" href="/downloads/barbarian-build22/BARBARIN.UZE" download="BARBARIN.UZE">Full blood edition</a><a class="btn" href="/downloads/barbarian-build22/BARBCENS.UZE" download="BARBCENS.UZE">Censored edition</a></div>
   <p><strong>Full blood:</strong> blood and decapitation enabled. <strong>Censored:</strong> no blood or decapitation; fatal strikes use an intact-body knockout.</p>
   <p>Copy the selected <code>.uze</code> to your SD card root and keep its filename. Each edition contains all required assets. Both UzeNet players must use the same edition and release.</p>
   <p>Continuous audio, gameplay, sync and paired networking verified in emulation. Physical hardware has not been tested.</p>
   <div class="downloadLinks"><a class="textLink" href="/downloads/barbarian-build22/README.txt">Release notes and controls</a><a class="textLink" href="/downloads/barbarian-build22/SHA256SUMS.txt">Checksums</a><a class="textLink" href="/downloads/barbarian-build22/source.zip">Source and verification</a></div>
  </section>
'''
for before, after in [('roms-before.html', 'roms.html'), ('downloads-before.html', 'downloads-index.html')]:
    text = (S / before).read_text()
    assert text.count(' </main>') == 1 and 'id="barbarian"' not in text
    (S / after).write_text(text.replace(' </main>', section + ' </main>'))

allowed = {'.c', '.cpp', '.h', '.s', '.inc', '.py', '.sh', '.mk', '.md', '.json',
           '.def', '.txt', '.png', '.gif', '.bmp', '.wav', '.raw', '.bin', '.dat',
           '.cfg', '.properties', '.patch', '.sid', '.mid', '.bas'}
skip = {'build', '__pycache__', '.git', '.pytest_cache', 'node_modules', '.codex',
        '.codex-remote-attachments', '.ssh', '.aws', 'default'}
files = {}
with zipfile.ZipFile(D / 'source.zip', 'x', zipfile.ZIP_DEFLATED) as z:
    def add(p, name):
        data = p.read_bytes()
        z.writestr(name, data)
        files[name] = hashlib.sha256(data).hexdigest()
    def tree(base, prefix):
        for directory, dirs, names in os.walk(base):
            dirs[:] = sorted(d for d in dirs if d not in skip)
            for name in sorted(names):
                p = Path(directory) / name
                if p.is_symlink():
                    continue
                if p.suffix.lower() not in allowed and p.name not in {'Makefile', 'COPYING', 'LICENSE'}:
                    continue
                if any(x in p.name.lower() for x in ('secret', 'credential', 'private-key')):
                    continue
                add(p, prefix + '/' + p.relative_to(base).as_posix())
    tree(R, 'uzebox-master/demos/Barbarian')
    add(R / 'default/Makefile', 'uzebox-master/demos/Barbarian/default/Makefile')
    tree(R.parents[1] / 'kernel', 'uzebox-master/kernel')
    for name in ('packrom.cpp', 'Makefile'):
        add(R.parents[1] / 'tools/packrom' / name, 'uzebox-master/tools/packrom/' + name)
    for p in R.parents[1].iterdir():
        if p.is_file() and ('license' in p.name.lower() or 'copying' in p.name.lower()):
            add(p, 'uzebox-master/' + p.name)
    fw = R.parents[2] / 'uzenet-master/custom-firmware'
    for name in ('client', 'include'):
        tree(fw / name, 'uzenet-master/custom-firmware/' + name)
    for p in fw.glob('*'):
        if p.is_file() and ('license' in p.name.lower() or 'copying' in p.name.lower()):
            add(p, 'uzenet-master/custom-firmware/' + p.name)
    for p in (R / 'build/amiga-ordinary-guard/verified').iterdir():
        if p.is_file():
            add(p, 'release-validation/' + p.name)
    add(R / 'build/amiga-ordinary-guard/verify_release.py', 'release-validation/verify_release.py')
    add(D / 'README.txt', 'release-validation/README.txt')
    for edition in ('original', 'public'):
        for name in ('Barbarian.elf', 'Barbarian.sym', 'Barbarian.lss', 'Barbarian.map', 'build.json', 'network_compat.h'):
            add(R / 'default/editions' / edition / name, 'release-validation/' + edition + '/' + name)
with zipfile.ZipFile(D / 'source.zip') as z:
    assert z.testzip() is None
    assert not any(Path(n).suffix.lower() in {'.rom', '.adf'} for n in z.namelist())
    for n, h in files.items():
        assert hashlib.sha256(z.read(n)).hexdigest() == h
    for row in m['editions'].values():
        assets = b''.join(z.read('uzebox-master/demos/Barbarian/data/' + n)
                          for n in ('BARB-GFX.DAT', 'BARB-SPC.DAT', 'BARB-SFX.DAT', 'BARB-SCORE.DAT'))
        assert assets == (D / row['filename']).read_bytes()[61952:]
(D / 'source-files.json').write_text(json.dumps(files, indent=2) + '\n')
m.update(publication_date='2026-11-25', catalog_build=22, catalog_id=29,
         room_rom_id='BARBNET1', source_sha256=sha(D / 'source.zip'),
         source_file='source.zip', public_edition_catalogued=False,
         edition_catalog_note='Both editions retain verified BARBNET1 room IDs with distinct compatibility hashes; censored edition is offered through static downloads.')
(D / 'release.json').write_text(json.dumps(m, indent=2) + '\n')
checks = ''.join(f'{sha(p)}  {p.name}\n' for p in sorted(D.iterdir()) if p.is_file())
(D / 'SHA256SUMS.txt').write_text(checks)
print(json.dumps(dict(stage=str(S), source_files=len(files), source_bytes=(D / 'source.zip').stat().st_size,
                      editions=m['editions'])))
