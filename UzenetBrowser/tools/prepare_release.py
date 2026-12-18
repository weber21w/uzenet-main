#!/usr/bin/env python3
"""Create an exact single-UZE publication stage, source archive and native proof."""
import argparse
import hashlib
import html
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tarfile
import tempfile
from check_bundle import check
from uzenet_rom_metadata import load
ROOT=Path(__file__).resolve().parents[1]

def sha(data):return hashlib.sha256(data).hexdigest()

def native_summary(proof,rom,assets=False):
    result=json.loads((proof/'result.json').read_text())
    raw=rom.read_bytes();crc=struct.unpack_from('<I',raw,0x14e)[0]
    assert result['rom_info']['crc32']==crc,'native proof belongs to another program build'
    assert result['startup_registers']['sp']<=0x0eff and result['initial_palette']==[0,255,7,56,192,63,248,199]
    assert len(result['checked_scanlines'])>=6 and all(line['valid'] and line['line_cycles']==1820 for line in result['checked_scanlines'])
    assert {sample['mode'] for sample in result['raster']}=={5,7}
    if assets:assert result['asset_loaded']==1
    return dict(passed=True,rom_sha256=sha(raw),program_crc32=crc,startup_sp=result['startup_registers']['sp'],
                initial_palette=result['initial_palette'],asset_loaded=result['asset_loaded'],raster=result['raster'],
                scanlines=result['checked_scanlines'],mailbox=result['mailbox'])

def source_members():
    """Select public source explicitly; deployment inventories/archives stay out."""
    suffixes={'.c','.h','.inc','.s','.S','.py','.cjs','.js','.json','.md','.rst','.txt','.service','.x','.cpp','.properties','.patch'}
    blocked={'default','build','node_modules','__pycache__','backups'}
    members=[]
    for name in ('Makefile','README.md','gameinfo.properties','official-rom.json'):
        path=ROOT/name
        if path.is_file() and not path.is_symlink():members.append(path)
    for directory in ('firmware','sdk','server','tests','tools','integration'):
        for base,directories,files in os.walk(ROOT/directory,followlinks=False):
            directories[:]=sorted(name for name in directories if name not in blocked and not name.startswith('.') and not (Path(base)/name).is_symlink())
            for name in sorted(files):
                file=Path(base)/name
                if name.startswith('.') or file.is_symlink():continue
                if file.suffix not in suffixes and name not in ('Makefile','COPYING'):continue
                members.append(file)
    # Only the frozen, general deployment source belongs in public source.
    for name in ('upgrade.py','runtime_health.py','test_upgrade.py','upgrade_preview.py','test_upgrade_preview.py','build_preview_payload.py','README.md'):
        path=ROOT/'deployment'/name
        if path.is_file() and not path.is_symlink():members.append(path)
    if (ROOT/'concurrency/health.py').is_file():members.append(ROOT/'concurrency/health.py')
    for name in ('package_inputs.py','emulator-input.patch','prepare_bridge.py','test_bridge_e2e.py','test_browser_e2e.cjs','test_public.cjs','README.md',
                 'bridge/bridge.py','bridge/guests.py','bridge/browser_rejoin.py','bridge/uzeweb_gateway.py','bridge/uzespy_gateway.py','bridge/test_uzeweb_gateway.py',
                 'frontend/app.js','frontend/uzenet.js','frontend/index.html',
                 'frontend/build.json','frontend/manifest.json','frontend/test_frontend.cjs',
                 'frontend/README.md','frontend/prepare_assets.py'):
        path=ROOT/'web-preview'/name
        if path.is_file() and not path.is_symlink():members.append(path)
    for name in ('prepare.py','apply_defaults.py','test_defaults.py','test_apply_defaults.py','README.md',
                 'staged/account_store.py','staged/manifest.json'):
        path=ROOT/'permissions'/name
        if path.is_file() and not path.is_symlink():members.append(path)
    return sorted(members)

def verify_source_archive(path):
    current={str(file.relative_to(ROOT)):sha(file.read_bytes()) for file in source_members()}
    archived={}
    with tarfile.open(path,'r:gz') as archive:
        for member in archive:
            if member.isdir():continue
            assert member.isfile() and member.name.startswith('UzenetBrowser/'),'unexpected archive member'
            relative=member.name[len('UzenetBrowser/'):]
            assert relative not in archived,'duplicate source archive member'
            archived[relative]=sha(archive.extractfile(member).read())
    assert archived==current,'source archive differs from current included project files'
    return archived

def source_archive(path):
    members=source_members()
    with tarfile.open(path,'w:gz') as archive:
        directory=tarfile.TarInfo('UzenetBrowser/default');directory.type=tarfile.DIRTYPE;directory.mode=0o755;archive.addfile(directory)
        for file in members:archive.add(file,arcname='UzenetBrowser/'+str(file.relative_to(ROOT)),recursive=False)
    return verify_source_archive(path)

def prepare(stage,production,diagnostic):
    m=load(ROOT/'official-rom.json');rom=ROOT/'default/UZEBROWS.uze';raw=rom.read_bytes();check(rom,m)
    public=stage/'public';public.mkdir(parents=True,exist_ok=True)
    production_result=native_summary(production,rom,True)
    diagnostic_result=native_summary(diagnostic,ROOT/'default/UZEBROWS-test.uze')
    diagnostic_raw=json.loads((diagnostic/'result.json').read_text())
    preview=diagnostic_raw.get('server_preview');assert preview and preview['exact_image_lines']==192
    validation=dict(rom_sha256=sha(raw),release_checks_passed=True,native_production=production_result,
                    native_diagnostic=diagnostic_result,server_preview=dict(home_commands=preview['home_commands'],
                    picture_commands=preview['picture_commands'],exact_image_lines=preview['exact_image_lines'],
                    transport=preview['transport']),physical_hardware_tested=False)
    if m['build']>=2:
        website=ROOT/'web-preview/proof'
        result=json.loads((website/'browser-result.json').read_text())
        assert result['passed'] and result['romSha256']==sha(raw) and result['romBytes']==len(raw)
        assert all(result[key] for key in ('actualWasm','actualAvr','realIdentity','realTlsRoom',
                                          'regularAccountWithoutSsh','temporaryIdentityCleanup'))
        assert result['pictureBytesCompared']==192*72 and result['pageErrors']==[]
        if m['build']>=3:
            inputs=json.loads((ROOT/'web-preview/frontend/wasm-browser-proof.json').read_text())
            assert inputs['romSha256']==sha(raw) and inputs['simultaneousInputs'] is True
            assets=json.loads((ROOT/'web-preview/frontend/manifest.json').read_text())['public_files']
            assert inputs['emulatorSha256']=={name:assets[name] for name in ('cuzebox.js','cuzebox.wasm')}
            validation['simultaneous_inputs']={'passed':True,'actual_gpio':True,'joypad':True,'host_mouse_movement_and_click':True,'host_uzebus_keyboard':True,'emulator_sha256':inputs['emulatorSha256']}
        validation['website_emulator']={key:result[key] for key in (
            'passed','build','version','romBytes','romSha256','actualWasm','actualAvr',
            'realIdentity','realTlsRoom','regularAccountWithoutSsh','pictureBytesCompared',
            'publicHttps','temporaryIdentityCleanup','pageErrors','elapsedSeconds')}
        (public/'website-validation.json').write_text(json.dumps(validation['website_emulator'],indent=2)+'\n')
        for name in ('browser-home.png','browser-picture.png','browser-website.png'):
            shutil.copyfile(website/name,public/name)
    shutil.copyfile(rom,public/m['file_name'])
    for name in ('server-home.png','server-picture.png'):shutil.copyfile(diagnostic/name,public/name)
    shutil.copyfile(production/'production-cycles.png',public/'production-cycles.png')
    notes=f"""{m['title']} v{m['version']} - build {m['build']} ({m['release_date']})

Room ROM ID: {m['room_rom_id']}
SHA-256: {sha(raw)}

Copy only {m['file_name']} to the SD-card root and retain this filename.
The padded UZE contains its complete startup image payload. No separate runtime
data file is needed. Requires Bootloader 5 and at least 128 KiB SPI RAM, plus a
provisioned ESP8266 running compatible Uzenet firmware for online browsing.

The dedicated server service uses tunnel 11 and requires room.use/browser.use.
It does not use game matchmaking or consume a game session. Chromium runs on
the server; the console receives 64-column text and eight-color picture bands.

D-pad up/down: scroll. Left/right: select item. A: open. B: back.
L/R: page. X: enter URL. Y: picture. START: reload. SELECT: keyboard.
Keyboard: arrows choose, A types, B deletes, START saves a field or opens a URL.
Activate the form's submit button after saving its fields. X cancels editing.
Joypad, mouse and UzeBus keyboard can operate together. Mouse left-click opens
an action on its text row; right-click goes back. A keyboard types directly into
an active URL/form field. Enter saves/opens, Escape cancels/goes back, arrows
navigate, Page Up/Down scroll, and Ctrl+L or F6 enters a URL.
When a connection fails, START retries immediately.
The service permits four independent account/guest sessions.

Website emulator: https://uzenet.us/try/browser/
Sign in with room.use and browser.use, then connect. The page runs the real
cartridge, with emulated SPI RAM and authenticated Room channel 11 networking.

{m['release_notes']}

Native screenshots are actual emulator PORTC captures. Server page/picture
preview commands were injected through the diagnostic mailbox; that preview
does not itself establish full UART/ESP transport coverage. See validation.json
for the precise checks. Physical hardware qualification remains pending.

Build from source: extract source.tar.gz, install AVR GCC/binutils and a host
C++ compiler, then run make in UzenetBrowser. Server requirements and setup are
documented in server/README.md. The preview page links its exact emulator and
frontend sources separately.
"""
    (public/'README.txt').write_text(notes)
    source_files=source_archive(public/'source.tar.gz')
    with tempfile.TemporaryDirectory(prefix='uzebrowser-release-source-') as temporary:
        root=Path(temporary)
        with tarfile.open(public/'source.tar.gz','r:gz') as archive:archive.extractall(root)
        rebuilt=subprocess.run(['make','-j2','all'],cwd=root/'UzenetBrowser',text=True,capture_output=True,timeout=90)
        assert rebuilt.returncode==0,rebuilt.stdout+rebuilt.stderr
        rebuilt_bytes=(root/'UzenetBrowser/default/UZEBROWS.uze').read_bytes()
        assert rebuilt_bytes==raw,'source archive does not reproduce the complete UZE'
    assert verify_source_archive(public/'source.tar.gz')==source_files,'project source changed during reproduction'
    reproduction=dict(passed=True,rom_sha256=sha(raw),bytes=len(raw),command='make -j2 all',same_program_and_dependency_bytes=True,
                      current_project_files_verified=True,project_file_count=len(source_files),project_files_sha256=source_files)
    (public/'source-reproduction.json').write_text(json.dumps(reproduction,indent=2)+'\n')
    validation['source_reproduction']=reproduction
    (public/'validation.json').write_text(json.dumps(validation,indent=2)+'\n')
    checksums=''.join(f'{sha(file.read_bytes())}  {file.name}\n' for file in sorted(public.iterdir()) if file.is_file() and file.name!='SHA256SUMS.txt')
    (public/'SHA256SUMS.txt').write_text(checksums)
    m.update(directory=f"uzenet-browser-build{m['build']}",sha256=sha(raw),file_size=len(raw),
             files={file.name:sha(file.read_bytes()) for file in sorted(public.iterdir()) if file.is_file()})
    (stage/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
    title=html.escape(m['title']);version=html.escape(m['version']);directory=m['directory']
    card=f'''  <section class="card pageCard" id="uzenet-browser">
    <h2>{title}</h2>
    <p>Uzebox &middot; v{version} &middot; {m['release_date']} build {m['build']} &middot; {len(raw)/1024:.2f} KiB &middot; Requires 128 KiB SPI RAM</p>
    <p>{html.escape(m['description'])} Uses the dedicated Uzenet browser service and compatible provisioned ESP8266 firmware.</p>
    <p><img src="/downloads/{directory}/server-picture.png" width="512" height="400" alt="Actual Uzebox emulator capture showing high resolution text and an eight-color server picture" style="max-width:100%;height:auto;image-rendering:pixelated"></p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/@ROM_ID@/download" download="{m['file_name']}">Download {m['file_name']}</a><a class="btn" href="/try/browser/">Try in your browser</a></div>
    <p>Copy only <code>{m['file_name']}</code> to your SD-card root and keep its filename. All required SD data is embedded in this single file.</p>
    <p>Native emulator rendering and server protocol checks passed. Physical hardware qualification remains pending.</p>
    <p class="hint releaseHash">Build {m['build']} SHA-256: <code>{m['sha256']}</code></p>
    <div class="downloadLinks"><a class="textLink" href="/downloads/{directory}/README.txt">Release notes and controls</a><a class="textLink" href="/downloads/{directory}/SHA256SUMS.txt">Checksums</a><a class="textLink" href="/downloads/{directory}/source.tar.gz">Source and verification</a><a class="textLink" href="/downloads/{directory}/validation.json">Test results</a></div>
  </section>
'''
    (stage/'card.html').write_text(card)
    print(json.dumps(dict(stage=str(stage),build=m['build'],sha256=m['sha256'],bytes=len(raw),files=len(m['files']))))
    return m

def main():
    build=load(ROOT/'official-rom.json')['build']
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output',type=Path,default=ROOT/f'default/release-build{build}')
    p.add_argument('--production-proof',type=Path,default=ROOT/f'default/proof-release{build}-production')
    p.add_argument('--diagnostic-proof',type=Path,default=ROOT/f'default/proof-release{build}-diagnostic')
    a=p.parse_args();prepare(a.output.resolve(),a.production_proof.resolve(),a.diagnostic_proof.resolve())

if __name__=='__main__':main()
