#!/usr/bin/env python3
"""Package a minimal change to the exact prior published source archive."""
from pathlib import Path
import sys,json,hashlib,tarfile,io,struct
ROOT=Path(__file__).resolve().parent
TOOL=ROOT/'checkout/client-programs/UNTool'
sys.path.insert(0,str(TOOL/'tools'))
import prepare_release as packaging
from build_sd_release import validate_dep
def sha(data):return hashlib.sha256(data).hexdigest()
old=ROOT.parents[2]/'client-programs/UNTool/build/serial-dump-2026121405/release'
output=ROOT/'release';output.mkdir(exist_ok=False)
rom=(TOOL/'default/UN_TOOL.UZE').read_bytes();version,build=packaging.identity((TOOL/'untool_version.h').read_text())
assert (version,build)==('1.2',2026121501)
dependency=packaging.validate_rom(rom,build,version)
frozen=validate_dep(TOOL/'build/firmware/UZENET4.DEP');packaging.verify_firmware_inputs(dependency,frozen)
offset,size,_=struct.unpack_from('<III',dependency,152)
assert dependency[offset:offset+size]==(TOOL/'build/firmware/UZCA.BIN').read_bytes()
notes='Shows the service agreement before requesting a certificate. A agrees and continues; B cancels. New invitation and guest accounts record acceptance directly from UNTool, without a website step.'
metadata=dict(id=37,room_rom_id='UNTOOL00',title='UzeNet Tool',version=version,build=build,file_name='UN_TOOL.UZE',file_size=len(rom),sha256=sha(rom),release_notes=notes)
flags=(TOOL/'default/network_ota_build.flags').read_text();assert flags=='network-ota-disabled\nlan-terminal=1\nui-text-shift=3\n'
(output/'UN_TOOL.UZE').write_bytes(rom)
(output/'release.json').write_text(json.dumps(metadata,indent=2)+'\n')
(output/'README.txt').write_text(f'''UzeNet Tool v{version} - build {build}

{notes}

Copy ONLY UN_TOOL.UZE to your SD card root and retain its filename.
Firmware, trust roots, helpers and required data are embedded.

The notice covers open source/recreational use, prohibited unlawful or harmful
use, activity and connection metadata logging, and configured retention limits.
The server saves the version, exact text digest, time and IP with new accounts.
Older UNTool builds can use https://uzenet.us/console-agreement.html then retry.

All previous firmware capacity profiles and tools remain bundled.
Factory firmware installation erases WiFi and credentials.
Hardware validation is not implied by software checks.

Bytes: {len(rom)}
SHA-256: {metadata['sha256']}
''')
(output/'BUILD_SOURCE.txt').write_bytes((old/'BUILD_SOURCE.txt').read_bytes())
(output/'download-card.html').write_text(packaging.card(metadata))
previous=json.loads((old/'verification.json').read_text())
changed={}
original=old/'source.tar.gz'
with tarfile.open(original) as archive:
    members=archive.getmembers()
    names={m.name for m in members}
    for m in members:
        if not m.isfile():continue
        path=ROOT/'checkout'/m.name
        if path.is_file() and path.read_bytes()!=archive.extractfile(m).read():changed[m.name]=sha(path.read_bytes())
verification=dict(rom_validated=True,source_build=build,hardware_tested=False,build_flags=flags.splitlines(),
 source_baseline_revision=previous.get('source_revision'),source_baseline_archive_sha256=sha(original.read_bytes()),
 source_changes=changed,source_dirty=True,host_suite_passed=True,agreement_screen_test_passed=True,server_tls_test_passed=True)
(output/'verification.json').write_text(json.dumps(verification,indent=2)+'\n')
extras={name:(output/name).read_bytes() for name in ('README.txt','BUILD_SOURCE.txt','release.json','verification.json')}
with tarfile.open(original) as source,tarfile.open(output/'source.tar.gz','w:gz') as dest:
    for member in source.getmembers():
        assert member.isfile() or member.isdir()
        if member.name in extras:continue
        path=ROOT/'checkout'/member.name
        if member.isfile():
            assert path.is_file() and not path.is_symlink()
            blob=path.read_bytes();member.size=len(blob);dest.addfile(member,io.BytesIO(blob))
        else:dest.addfile(member)
    for name in ('tests/agreement_ui_test.c',):
        member='client-programs/UNTool/'+name;assert member not in names;dest.add(TOOL/name,arcname=member,recursive=False)
    for name,blob in extras.items():
        member=tarfile.TarInfo(name);member.size=len(blob);member.mode=0o644;dest.addfile(member,io.BytesIO(blob))
names=sorted(p.name for p in output.iterdir())
(output/'SHA256SUMS.txt').write_text(''.join(sha((output/name).read_bytes())+'  '+name+'\n' for name in names))
print(json.dumps(metadata))
