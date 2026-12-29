#!/usr/bin/env python3
"""Prepare one immutable, self-contained UNTool release and matching publication files."""
from __future__ import annotations
import argparse
import hashlib
import html
import io
import json
import re
import struct
import subprocess
import tarfile
import tempfile
from pathlib import Path
import zlib
from fetch_release_inputs import CACHE_PATH
from build_sd_release import BASE, ACTIVE, TOTAL, DEP_LEN_OFF, validate_dep, validate_ca

TOOL = Path(__file__).resolve().parents[1]
REPO = TOOL.parents[1]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def identity(header):
    version = re.search(r'^#define UNTOOL_VERSION "([0-9]+\.[0-9]+)"$', header, re.M)
    build = re.search(r'^#define UNTOOL_BUILD ([0-9]{10})UL$', header, re.M)
    if not version or not build:
        raise ValueError('Missing or invalid UNTool version/build')
    return version[1], int(build[1])


def validate_rom(rom, build, version=None):
    if len(rom) != TOTAL or rom[:6] != b'UZEBOX':
        raise ValueError('Release must be the complete padded UN_TOOL.UZE')
    size = struct.unpack_from('<I', rom, 8)[0]
    program = rom[512:512+size]
    if not 1 <= size <= 61440 or zlib.crc32(program) & 0xffffffff != struct.unpack_from('<I', rom, 334)[0]:
        raise ValueError('Invalid AVR program size/CRC')
    if version is not None and ('UzeNet Tool v'+version+'\0').encode() not in program:
        raise ValueError('ROM version does not match the source header')
    if program.count(b'UZROMID1UNTOOL00' + struct.pack('<I', build)) != 1:
        raise ValueError('ROM identity does not match the source build')
    if struct.unpack_from('<I', rom, DEP_LEN_OFF)[0] != TOTAL-BASE:
        raise ValueError('Invalid dependency length')
    if rom[512+size:BASE] != b'\xff'*(BASE-512-size) or rom[ACTIVE:] != b'\xff'*(TOTAL-ACTIVE):
        raise ValueError('ROM padding, update staging or journal is not blank')
    dependency = validate_dep_bytes(rom[BASE:ACTIVE])
    if any(dependency[offset:offset+8] != marker for offset, marker in (
        (144,b'UZCAEMB1'),(176,b'UZTOOL01'),(240,b'UZTERM01'),
        (272,b'UZWIFI01'),(304,b'UZBOOT01'),(336,b'UZDIAG01'),(368,b'UZENRL01'),(400,b'UZINST01'),(432,b'UZSDMP01'),(464,b'UZSSLI01'))):
        raise ValueError('Missing embedded trust roots or required helper')
    return dependency


def validate_dep_bytes(data):
    # Reuse the same CRC/geometry validators used by the packrom release builder.
    from build_firmware_dependency import validate
    validate(data)
    if data[104:112] != b'UZNETFW4':
        raise ValueError('Release does not contain ESP8266 UzeNet firmware')
    return data


def verify_firmware_inputs(dependency, frozen):
    """Both capacity profiles must match the declared, validated build input."""
    n=struct.unpack_from('<I',frozen,16)[0]
    if dependency[:144]!=frozen[:144] or dependency[512:512+n]!=frozen[512:512+n]:
        raise ValueError('Embedded firmware differs from the declared frozen input')
    if dependency[208:228]!=frozen[208:228]:
        raise ValueError('Embedded 1 MiB firmware header differs from the declared input')
    if frozen[208:216]==b'UZFW1M01':
        offset,size,_=struct.unpack_from('<III',frozen,216)
        if dependency[offset:offset+size]!=frozen[offset:offset+size]:
            raise ValueError('Embedded 1 MiB firmware differs from the declared input')


def card(metadata):
    build = str(metadata['build'])
    date = f'{build[:4]}-{build[4:6]}-{build[6:8]}'
    return f'''  <section class="card pageCard" id="uzenet-tool">
    <h2>UzeNet Tool</h2>
    <p>Uzebox / ESP8266 &middot; v{metadata['version']} &middot; {date} build {build} &middot; {metadata['file_size']/1048576:.2f} MiB</p>
    <p>{html.escape(metadata['release_notes'])}</p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/37/download" download="UN_TOOL.UZE">Download UN_TOOL.UZE</a></div>
    <p>Copy only <code>UN_TOOL.UZE</code> to your SD card root and keep its filename. All required data is embedded.</p>
    <p>SHA-256: <code>{metadata['sha256']}</code></p>
    <p><a href="/downloads/untool-{build}/README.txt">Release notes</a> &middot; <a href="/downloads/untool-{build}/SHA256SUMS.txt">Checksums</a> &middot; <a href="/downloads/untool-{build}/source.tar.gz">Source and verification</a></p>
  </section>
'''


def source_archive(destination, extra):
    files = subprocess.check_output(['git','ls-files','--cached'],cwd=REPO,text=True).splitlines()
    with tarfile.open(destination, 'w:gz') as archive:
        for name in sorted(set(files)):
            if name != 'LICENSE' and not name.startswith(('client-programs/UNTool/','custom-firmware/','uzenet-common/','.github/workflows/untool.yml')):
                continue
            path = REPO/name
            if path.is_symlink() or not path.is_file():
                raise ValueError('Unexpected source path: '+name)
            archive.add(path,arcname=name,recursive=False)
        # The cached archive was checksum-verified before this function is called.
        with tarfile.open(TOOL/CACHE_PATH) as inputs:
            for member in inputs.getmembers():
                if member.name.startswith('uzebox/'):
                    archive.addfile(member, inputs.extractfile(member))
        for name in ('UZENET4.DEP','UZCA.BIN'):
            archive.add(TOOL/'build/firmware'/name,arcname='client-programs/UNTool/build/firmware/'+name)
        for name, data in extra.items():
            member = tarfile.TarInfo(name)
            member.size = len(data)
            member.mode = 0o644
            archive.addfile(member,io.BytesIO(data))


def prepare(output, rom_path, notes):
    if output.exists():
        raise ValueError('Output already exists; choose a new immutable release directory')
    version, build = identity((TOOL/'untool_version.h').read_text())
    rom = rom_path.read_bytes()
    dependency = validate_rom(rom, build, version)
    flags = (rom_path.parent/'network_ota_build.flags').read_text()
    if 'network-ota-disabled\n' not in flags:
        raise ValueError('Bench network OTA builds are not public releases')
    if not re.search(r'^serial-dump=[01]$', flags, re.M) or not re.search(r'^ui-text-shift=[0-6]$', flags, re.M) or not re.search(r'^lan-debug=[01]$', flags, re.M):
        raise ValueError('Missing build feature selection')
    subprocess.run(['python3',str(TOOL/'tools/fetch_release_inputs.py'),'--check'],check=True)
    # Verify that the code being distributed embeds exactly the declared inputs.
    frozen = validate_dep(TOOL/'build/firmware/UZENET4.DEP')
    verify_firmware_inputs(dependency,frozen)
    profile_note=('Includes automatic 1 MiB and 2/4 MiB selection. ESP firmware OTA is disabled\n'
        'on 1 MiB. Both firmware sizes keep all UzeNet services and BL6 (:6060);\n'
        'MQTT, mDNS, WPS and SmartConfig AT services are omitted on both sizes.' if frozen[208:216]==b'UZFW1M01'
        else 'Requires at least 2 MiB flash; there is no 1 MiB image in this release.')
    if re.search(r'^serial-dump=0$', flags, re.M):
        profile_note+='\nSD serial capture is omitted; opt-in :6060 LAN Debug is included.'
    ca = (TOOL/'build/firmware/UZCA.BIN').read_bytes()
    validate_ca(TOOL/'build/firmware/UZCA.BIN')
    offset, size, _ = struct.unpack_from('<III',dependency,152)
    if dependency[offset:offset+size] != ca:
        raise ValueError('Embedded roots differ from the declared input')
    metadata = dict(id=37,room_rom_id='UNTOOL00',title='UzeNet Tool',version=version,
        build=build,file_name='UN_TOOL.UZE',file_size=len(rom),sha256=sha(rom),release_notes=notes)
    readme = f'''UzeNet Tool v{version} - build {build}

{notes}

Copy ONLY UN_TOOL.UZE to the SD card root and retain its filename.
Firmware, trust roots, helpers and required data are embedded.

First-time setup: see client-programs/UNTool/docs/FIRST_SETUP.md in source.tar.gz.
Factory installation erases WiFi and credentials.
{profile_note}

Build selection:
{flags}
Bytes: {len(rom)}
SHA-256: {metadata['sha256']}
Hardware validation is not implied by software checks.
'''
    instructions = '''Source build from the archive root (AVR GCC 7.3, make, C++ and Python 3):
mkdir -p uzebox/bin
make -C uzebox/tools/packrom release DEST_DIR=../../bin
make -C client-programs/UNTool/default SERIAL_DUMP={dump} LAN_DEBUG={dbg} UI_TEXT_SHIFT={shift} UZEBOX_ROOT=../../../uzebox
Only client-programs/UNTool/default/UN_TOOL.UZE goes on the SD card.
Frozen firmware inputs are included; firmware overlay source and SDK locks are
under custom-firmware. No private credentials or SDK build tree is required.
'''.format(dump=re.search(r'serial-dump=(\d)',flags)[1],dbg=re.search(r'lan-debug=(\d)',flags)[1],shift=re.search(r'ui-text-shift=(\d)',flags)[1])
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.untool-release-',dir=output.parent) as temp:
        pending = Path(temp)/output.name
        pending.mkdir()
        (pending/'UN_TOOL.UZE').write_bytes(rom)
        (pending/'release.json').write_text(json.dumps(metadata,indent=2)+'\n')
        (pending/'README.txt').write_text(readme)
        (pending/'BUILD_SOURCE.txt').write_text(instructions)
        (pending/'download-card.html').write_text(card(metadata))
        (pending/'verification.json').write_text(json.dumps(dict(rom_validated=True,
            source_build=build,hardware_tested=False,build_flags=flags.splitlines(),
            source_revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=REPO,text=True).strip(),
            source_dirty=bool(subprocess.check_output(['git','status','--porcelain'],cwd=REPO,text=True))),indent=2)+'\n')
        extra = {name:(pending/name).read_bytes() for name in ('README.txt','BUILD_SOURCE.txt','release.json','verification.json')}
        source_archive(pending/'source.tar.gz',extra)
        names = sorted(p.name for p in pending.iterdir())
        (pending/'SHA256SUMS.txt').write_text(''.join(sha((pending/name).read_bytes())+'  '+name+'\n' for name in names))
        pending.rename(output)
    print(f'Prepared v{version} build {build}: {output} (not published)')
    return metadata


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build',action='store_true',help='fetch inputs and build the release ROM first')
    parser.add_argument('--serial-dump',action='store_true',
        help='include the SD serial capture logger instead of :6060 LAN Debug')
    parser.add_argument('--cc',default='avr-gcc',help='AVR GCC 7.3 compiler for --build')
    parser.add_argument('--rom',type=Path,default=TOOL/'default/UN_TOOL.UZE')
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--notes',required=True)
    args = parser.parse_args()
    if not args.notes.strip():
        parser.error('Release notes must not be empty')
    if args.build:
        if subprocess.check_output([args.cc,'-dumpversion'],text=True).strip() != '7.3.0':
            parser.error('Release builds require AVR GCC 7.3.0')
        subprocess.run(['python3',str(TOOL/'tools/fetch_release_inputs.py')],check=True)
        (TOOL/'build/uzebox/bin').mkdir(exist_ok=True)
        subprocess.run(['make','-C',str(TOOL/'build/uzebox/tools/packrom'),'release','DEST_DIR=../../bin'],check=True)
        subprocess.run(['make','-C',str(TOOL/'default'),'-j2','SERIAL_DUMP='+('1' if args.serial_dump else '0'),'UI_TEXT_SHIFT=3',
            'UZEBOX_ROOT=../build/uzebox','CC='+args.cc],check=True)
    try:
        prepare(args.output.resolve(),args.rom.resolve(),args.notes.strip())
    except ValueError as error:
        parser.exit(1,str(error)+'\n')


if __name__ == '__main__':
    main()
