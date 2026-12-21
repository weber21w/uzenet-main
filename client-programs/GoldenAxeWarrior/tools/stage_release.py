"""Stage the validated initial catalog release without uploading anything."""
from pathlib import Path
import hashlib
import json
import os
import shutil
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'default/.build'
stage = ROOT / 'default/release/build1'
assert not stage.exists(), 'Completed stages are immutable'
metadata = json.loads((ROOT / 'official-rom.json').read_text())
assert metadata == {'room_rom_id': 'GAWCO001', 'build': 1, 'title': 'Golden Axe Warrior'}
blob = (ROOT / 'default/GAW.UZE').read_bytes()
digest = hashlib.sha256(blob).hexdigest()
proof = json.loads((BUILD / 'publication-payload-check.json').read_text())
assert proof['passed'] and proof['sha256'] == digest
frontend = json.loads((BUILD / 'frontend-test/results.json').read_text())
assert frontend['passed'] and frontend['bootloader_preserved']
network = json.loads((BUILD / 'network-northern-grove-test/results.json').read_text())
assert network['passed'] and network['personal_defeat_pose_and_surviving_peer_battle']
stage.mkdir(parents=True)
(stage / 'GAW.UZE').write_bytes(blob)
proof['frontend'] = frontend
proof['paired_network'] = network
(stage / 'validation.json').write_text(json.dumps(proof, indent=2) + '\n')
shutil.copyfile(ROOT / 'tools/publish_release.py', stage / 'publish_release.py')
shutil.copyfile(ROOT / 'default/release/RELEASE_NOTES.txt', stage / 'RELEASE_NOTES.txt')
source = 'golden-axe-warrior-source-build1.zip'
files = {}
allowed = {'.c', '.h', '.s', '.inc', '.py', '.md', '.json', '.txt', '.cfg', '.ld', '.mk'}
skip = {'default', 'assets', '.git', '.agents', '.codex', '__pycache__', 'node_modules'}
with zipfile.ZipFile(stage / source, 'w', zipfile.ZIP_DEFLATED) as z:
    def add(path, name):
        data = path.read_bytes()
        z.writestr(name, data)
        files[name] = hashlib.sha256(data).hexdigest()
    for directory, dirs, names in os.walk(ROOT):
        dirs[:] = sorted(d for d in dirs if d not in skip)
        for name in sorted(names):
            path = Path(directory) / name
            if path.suffix.lower() in allowed or name in {'Makefile', '.gitignore'}:
                add(path, 'uzebox-master/demos/GoldenAxeWarrior/' + path.relative_to(ROOT).as_posix())
    add(ROOT / 'default/Makefile', 'uzebox-master/demos/GoldenAxeWarrior/default/Makefile')
    for name in ('rom_inventory.json',):
        add(ROOT / 'assets' / name, 'uzebox-master/demos/GoldenAxeWarrior/assets/' + name)
    kernel = ROOT.parents[1] / 'kernel'
    for path in sorted(kernel.rglob('*')):
        if path.is_file() and path.suffix.lower() in allowed:
            add(path, 'uzebox-master/kernel/' + path.relative_to(kernel).as_posix())
    for path in sorted(ROOT.parents[1].iterdir()):
        if path.is_file() and any(n in path.name.lower() for n in ('license', 'copying')):
            add(path, 'uzebox-master/' + path.name)
    add(stage / 'validation.json', 'release-validation/build1/validation.json')
    z.writestr('BUILDING.txt', 'Place your own matching SMS ROM at the path in README.md before building. The original SMS ROM, emulator binaries, local credentials and private server backups are not included. Optional integration tests use the external emulator/firmware paths described by their tools.\n')
with zipfile.ZipFile(stage / source) as z:
    assert z.testzip() is None
manifest = dict(metadata, version='2026-10-28 development build 1', bytes=len(blob), sha256=digest,
    source_file=source, source_sha256=hashlib.sha256((stage / source).read_bytes()).hexdigest(),
    source_files=files,
    description='Native Golden Axe Warrior development port for Uzebox with 34 rooms, original PSG music and optional two-player UzeNet co-op. Requires resident BL5 5.0.6+, SD card and 128 KiB SPI RAM. Copy GAW.UZE to the SD card root.',
    release_notes='Development build 1: 32 connected outdoor screens and two village interiors; original enemy encounters, combat, shops, inventory, priest checkpoints and feather travel. Includes the title and illustrated introduction, 13 complete PSG music tracks and six original sound effects. Optional UzeNet shares authoritative battles and exploration with trusted client hits and no PvP. Player defeat now has a 90-update wait and original death sound, followed by Game Over and a fresh Start retry. A surviving co-op partner keeps playing. Full dungeons, bosses, equipment progression, offensive magic and ending are unfinished. Connected retry after death still needs a dedicated paired test; physical hardware/public-server play is unverified. Uses 60,434 gameplay flash bytes and 3,559 static SRAM bytes. All banks are included in one GAW.UZE; both players must use this build. Source: https://uzenet.us/try/' + source)
(stage / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
print(json.dumps(dict(stage=str(stage), sha256=digest, bytes=len(blob), source_bytes=(stage / source).stat().st_size)))
