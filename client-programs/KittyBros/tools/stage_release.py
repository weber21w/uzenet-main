"""Stage the tested ROM, its timing evidence, and corresponding build sources."""
from pathlib import Path
import hashlib
import json
import re
import shutil
import tarfile

root=Path(__file__).resolve().parents[1]
stage=root/'build/release-20261027-build2'
stage.mkdir(parents=True,exist_ok=True)
blob=(root/'default/KittyBros.uze').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
validation=json.loads((root/'build/multiplayer-validation.json').read_text(encoding='utf-8-sig'))
assert digest==validation['rom_sha256']=='3cfa7a389b4936922cc7148a1439b6c08f33ff6db3a288cf7db430b5d4e176f2'
records=[]
for case in validation['timing']:
    timing=json.loads((root/'build/frame-timing'/case['case']/'results.json').read_text())
    assert timing['rom_sha256']==digest and len(timing['records'])==case['frames']
    for record in timing['records']:
        records.append(dict(record,case=case['case']))
assert len(records)==536 and not any(r['missed'] for r in records)
for name in ['cable','online_setup_avr']:
    assert validation[name]['rom_sha256']==digest
assert validation['cable']['matched_frames']>=120
assert validation['room_integration']['packet_loss']['compatibility']=='15841952'
(stage/'KITTYBRS.UZE').write_bytes(blob)
(stage/'timing-results.json').write_text(json.dumps(dict(rom_sha256=digest,records=records),indent=2)+'\n')
(stage/'timing-summary.json').write_text(json.dumps(dict(rom_sha256=digest,frames=len(records),misses=0,
    minimum_margin_cycles=min(r['margin_cycles'] for r in records),scenarios=validation['timing']),indent=2)+'\n')
shutil.copyfile(root/'build/multiplayer-validation.json',stage/'validation.json')

files={}
def add(file, relative):
    data=file.read_bytes()
    assert not re.search(rb'^-----BEGIN (?:RSA )?PRIVATE KEY-----\r?$',data,re.M)
    files[relative]=(file,hashlib.sha256(data).hexdigest())
project_prefix=Path('uzebox-master/demos/KittyBros')
for name in ['KittyBros.c','kitty_link.c','kitty_link.h','kitty_transport.h','game.h','kitty_view.h','kitty_network.c','kitty_network.h','kitty_audio.h',
             'Makefile','build.ps1','test.ps1','gameinfo.properties','LICENSE','README.md',
             'GAMEPLAY_AUDIT.md','UZENET.md','default/Makefile']:
    add(root/name,project_prefix/name)
for name in ['data','kitty_mode13','tools','tests']:
    for file in (root/name).rglob('*'):
        if file.is_file() and '__pycache__' not in file.parts and file.suffix not in ('.pyc','.exe','.o'):
            add(file,project_prefix/file.relative_to(root))
uzebox=root.parents[1]
allowed={'.c','.cpp','.h','.s','.inc','.x','.ld','.md','.txt','.mk','.properties','.sh'}
for directory in ['kernel','tools/packrom']:
    for file in (uzebox/directory).rglob('*'):
        if file.is_file() and (file.suffix.lower() in allowed or file.name.lower() in ('makefile','license','copying')):
            add(file,Path('uzebox-master')/file.relative_to(uzebox))
font=uzebox/'demos/tutorial/data/font-8x8-full.inc'
add(font,Path('uzebox-master/demos/tutorial/data')/font.name)
firmware=Path('C:/uzenet-master/custom-firmware')
for directory in ['client','include']:
    for file in (firmware/directory).glob('*'):
        if file.is_file() and file.suffix.lower() in ('.c','.h','.s','.md'):
            add(file,Path('uzenet-master/custom-firmware')/file.relative_to(firmware))
add(firmware/'src/un_wire.c',Path('uzenet-master/custom-firmware/src/un_wire.c'))
for directory in ['src','server','tests']:
    for file in (firmware/directory).rglob('*'):
        if file.is_file() and '__pycache__' not in file.parts and file.suffix.lower() in ('.c','.h','.inc','.py','.sh','.md'):
            add(file,Path('uzenet-master/custom-firmware')/file.relative_to(firmware))
for directory in ['uzenet-room']:
    for file in (firmware.parent/directory).rglob('*'):
        if file.is_file() and '__pycache__' not in file.parts and (file.suffix.lower() in ('.c','.h','.inc','.py','.sh','.md') or file.name=='Makefile'):
            add(file,Path('uzenet-master')/file.relative_to(firmware.parent))
for name in ['uzenet-identity/uzenet-identity-client.c','uzenet-identity/uzenet-identity-client.h',
             'uzenet-identity/uzenet-permissions.h','uzenet-audit/native.c','uzenet-audit/native.h']:
    add(firmware.parent/name,Path('uzenet-master')/name)
add(firmware.parent/'LICENSE',Path('uzenet-master/LICENSE'))
for file in firmware.glob('LICENSE*'):
    add(file,Path('uzenet-master/custom-firmware')/file.name)
with tarfile.open(stage/'source.tar.gz','w:gz') as archive:
    for relative,(file,_) in sorted(files.items()):
        archive.add(file,arcname=str(Path('KittyBros-source')/relative))
(stage/'source-sha256.json').write_text(json.dumps({str(k):v[1] for k,v in sorted(files.items())},indent=2)+'\n')
manifest=dict(room_rom_id='KITTYBR1',build=2,title='KittyBros',version='2026-10-27 Four-player prediction',
    file_name='KITTYBRS.UZE',file_size=len(blob),sha256=digest,
    description='Single-screen cat platform action: bump ledges and kick rats, dogs and hopping pests. One or two local players, four across two UzeLink consoles, or four Uzenet consoles. Includes fireballs, ice, bonus rounds and cat PCM sounds.',
    release_notes='Build 2 adds four-player UzeLink (two controllers per console) and Uzenet (one cat per console), cat PCM sounds, immediate local movement previews, video-clock local animation and safe smoothing of small horizontal corrections. Physics, collisions, kills, coins and scoring remain confirmed-only. Cable input delay is two frames; Internet delay is negotiated equally, capped at four frames. Simulation/video run at 60 Hz; four-player sprites alternate at 30 Hz each. All consoles need this build. Mode 13, 240x208, 56 RAM tiles; program 48778 bytes, static SRAM 3580, stack/runtime budget 516. The final ROM passed 536 AVR deadline samples with zero misses, 120 matching paired-AVR cable states, native gameplay/rendering/transport tests, and 640 matching native frames per console through a real local TLS/UDP Room endpoint with packet loss. Physical hardware and live Internet gameplay remain unverified. Uzenet requires provisioned custom UART v4 firmware and saved 9600-baud boot settings; SPI RAM is not required. Gameplay is not yet frame-exact to the NES reference. GPL-3.0-or-later sources and build/test dependencies: https://uzenet.us/downloads/kittybros-build2/source.tar.gz.',
    source_sha256=hashlib.sha256((stage/'source.tar.gz').read_bytes()).hexdigest())
(stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(dict(stage=str(stage),files=len(files),rom_sha256=digest,source_bytes=(stage/'source.tar.gz').stat().st_size)))
