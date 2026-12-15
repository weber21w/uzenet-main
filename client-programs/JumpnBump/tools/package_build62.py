"""Package build 62 with its matching production sources and retained validation."""
from pathlib import Path
import hashlib,json,os,shutil,tarfile
root=Path(__file__).resolve().parents[1];repo=root.parents[1];uzebox=repo.parent/'uzebox-master'
out=root/'tests/build/release62';downloads=out/'downloads';downloads.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected='a2cbeec1558e242365d871e0d00b1dae1543d5b06e2d430c28d7d735cfa2ad74'
assert json.loads((root/'official-rom.json').read_text())['build']==62
assert sha(root/'default/JUMPNBMP.UZE')==expected
measurement=json.loads((root/'tests/collect_bounds_measurement.json').read_text())
assert measurement['rom_sha256']==expected and measurement['unit_cases']==914090
assert measurement['render_updates']==22000 and measurement['render_misses']==0
audit=json.loads((root/'tests/build/assembly62-audit/results.json').read_text())
assert audit['passed'] and audit['candidate_rom_sha256']==expected and audit['linked_objects']==42
browser={}
for name in ['motion-browser','respawn-browser','publish62-butterfly-browser']:
    value=json.loads((root/'tests/build'/(name+'.json')).read_text())
    assert value['passed'] and value['rom_sha256']==expected,name
    browser[name]=value;shutil.copyfile(root/'tests/build'/(name+'.json'),out/(name+'.json'))
validation={'build':62,'rom_sha256':expected,'passed':True,'avr_collector_cases':914090,
            'current_cuex_render_updates':22000,'render_deadline_misses':0,
            'host_minimum_margin_cycles':6209,'client_minimum_margin_cycles':4233,
            'native_assembly_objects':42,'local_browser_checks':list(browser),
            'known_live_online_startup_error':'E1 / invalid request 248; successful live startup and late join unestablished',
            'hardware_certified':False}
(out/'validation.json').write_text(json.dumps(validation,indent=2)+'\n')
notes="""Jump'n Bump UzeNet build 62 (development), 2026-10-30

Play: https://uzenet.us/try/
Cartridge: https://uzenet.us/api/roms/25/download
ROM SHA256: a2cbeec1558e242365d871e0d00b1dae1543d5b06e2d430c28d7d735cfa2ad74
Keep the complete JUMPNBMP.UZE on SD, including its asset trailer.
All players must use matching builds.

Since published build 57: faster SFX mixing, a pruned private kernel with
hand-written startup/UART routines, aligned source-row stepping and tighter
assembly collector bounds. One original yellow 8x8 butterfly animates through
six frames, draws last, and skips entirely when tile capacity/time is short.
Production uses 42 native AVR assembly objects; some maintained assembly still
preserves compiler-derived instructions. No project C compilation or LTO remains.
Flash: 61,302 / 61,440 bytes (138 free). Static SRAM: 3,871 bytes.
Bulk SPI timing retains 17 cycles. The appended SD/audio assets are unchanged.
Build 56's hardware-incompatible 16-cycle experiment remains withdrawn.

Latest checks: 914,090 AVR collector cases and 22,000 current-CUEX full-ROM
rendering updates with zero misses. Minimum measured margins: 6,209 host and
4,233 mixed client cycles. Independent original pixels, foreground, HUD, sparse
heads and edge pointers pass. All 8,256 offered client records drain. Browser
controls/visible gameplay, minimum-128-KiB respawn protection and butterfly
animation pass on the unchanged public jnb10 runtime. Native import replay,
raster CALL timing, linked asset alignment and memory checks also pass.
These are emulator tests, not hardware certification or a live online 60 Hz claim.

KNOWN ISSUE: live online startup previously reported LINK ERROR E1 / invalid
request 248. This release does not fix it. Successful real-room startup and
late human joining remain unestablished. Established-session UART stress tests
do not exercise real connection setup, internet latency/loss or late joining.

LOCAL/UZENET menu, B jump, foreground masks and rapid respawn protection blink
remain. Audio is 15,180 Hz. 128 KiB through 1 MiB RAM selects SFX only;
supported 2/4 MiB RAM selects music plus SFX. Hardware requires matching rebuilt
custom firmware; no new ESP binary is supplied.

source.tar.gz contains the exact game/private-kernel/assembly sources, assets,
build/conversion/test scripts, custom-firmware and packrom sources. The removed
kernel reference archive and its per-file manifest are included. Selected test
reports and historical assembly inputs preserve provenance. Use AVR GCC 7.3.0,
Python 3 and GNU make. Build uzebox-master/tools/packrom and install packrom in
uzebox-master/bin/, then run make in the game's default/. Historical publication
statements in project documents describe the state when each test was recorded.
browser-source.tar.gz is the corresponding unchanged public jnb10 source,
not the separate current CUEX checkout used for native timing tests.
The direct HTTPS RomUpdater catalog has its own staging workflow; this release
updates the official web catalog/browser selection and individual download.
"""
(downloads/'README.txt').write_text(notes,encoding='utf-8')
skip_dirs={'build','_obj_','.git','__pycache__','node_modules','dep','tmp','cuzebox','.ssh'}
skip_ext={'.o','.su','.elf','.hex','.lss','.map','.exe','.dll','.uze','.eep','.db','.sqlite','.so','.a',
          '.zip','.gz','.ncb','.sdf','.pdb','.obj','.lvl','.lib','.suo','.key','.pem'}
def files(base):
    for directory,dirs,names in os.walk(base):
        dirs[:]=sorted(d for d in dirs if d not in skip_dirs)
        for name in sorted(names):
            p=Path(directory)/name
            if p.is_symlink() or p.suffix.lower() in skip_ext or name in {'packrom','packromdbg'} or name.startswith('.env'):
                continue
            yield p
prefix='uzenet-master/client-programs/JumpnBump/';included={}
# Include the historical native inputs needed by differential tests/replay.
references=['assembly55-reference54/audio.s','assembly55-reference54/JumpnBump.elf','assembly55-reference54/JUMPNBMP.UZE',
            'assembly58-reference57/jnb_mix.s','butterfly59-reference58/game.s','butterfly59-reference58/m18_hot.s',
            'butterfly59-reference58/m18_dispatch.s','butterfly59-reference58/m18_frame.S',
            'kernel60-reference59/support.s','kernel60-reference59/JumpnBump.elf','kernel60-reference59/JUMPNBMP.UZE',
            'asm61-reference60/m18_blit.s','collect62-reference61/m18_collect.s',
            'collect62-reference61/JUMPNBMP.UZE','collect62-reference61/JumpnBump.elf']
evidence=['collect62-unit/results.json','collect62-opaque/results.json','collect62-host/results.json',
          'collect62-host/attempts.csv','collect62-client/results.json','collect62-client/attempts.csv',
          'collect62-profile/results.json','collect62-profile/attempts.csv','source61-profile/results.json',
          'source61-profile/attempts.csv','source61-host/results.json','source61-host/attempts.csv',
          'source61-client/results.json','assembly62-audit/results.json','kernel62-private-audit.json',
          'assembly62-build.log','publish62-native-checks.log','publish62-motion.log','publish62-respawn.log','publish62-butterfly.log']
with tarfile.open(downloads/'source.tar.gz','w:gz',compresslevel=6) as archive:
    def add(p,name):
        assert name not in included,name
        included[name]=sha(p);archive.add(p,arcname=name,recursive=False)
    for p in files(root):
        rel=p.relative_to(root)
        if rel.parts[0]=='default' and p.name!='Makefile':continue
        add(p,prefix+rel.as_posix())
    add(root/'kernel-reference/unused-upstream.tar.gz',prefix+'kernel-reference/unused-upstream.tar.gz')
    for name in references+evidence:
        add(root/'tests/build'/name,prefix+'tests/build/'+name)
    for p in files(uzebox/'tools/packrom'):add(p,'uzebox-master/'+p.relative_to(uzebox).as_posix())
    p=repo/'uzenet-uzebox-client/tools/uzenet_rom_metadata.py';add(p,'uzenet-master/'+p.relative_to(repo).as_posix())
    for folder in ['custom-firmware/client','custom-firmware/include','custom-firmware/src','custom-firmware/tests']:
        for p in files(repo/folder):
            if p.suffix.lower() in {'.c','.h','.s','.py','.md'}:add(p,'uzenet-master/'+p.relative_to(repo).as_posix())
    for base,top in [(repo,'uzenet-master'),(uzebox,'uzebox-master')]:
        for name in ['LICENSE','COPYING']:
            if (base/name).is_file():add(base/name,top+'/'+name)
with tarfile.open(downloads/'source.tar.gz','r:gz') as archive:
    for entry in archive:
        assert entry.isfile() and not entry.name.startswith('/') and '..' not in Path(entry.name).parts
        assert hashlib.sha256(archive.extractfile(entry).read()).hexdigest()==included[entry.name]
for name in ['kernel/startup.s','kernel/io_table.inc','kernel/uart_tx.s','kernel/controllers8.S','kernel/spiram.s',
             'kernel-reference/unused-upstream.tar.gz','kernel-reference/PRUNED.json','assembly/game.s',
             'assembly/support.s','assembly/production.mk','assembly/BASELINE.json','default/Makefile',
             'videoModeRcProAm/m18_collect.s','videoModeRcProAm/m18_blit.s','data/mode18_sprites.inc']:
    assert prefix+name in included,name
(out/'source-manifest.json').write_text(json.dumps(included,indent=2)+'\n')
browser_source=root/'tests/build/release57/downloads/browser-source.tar.gz'
assert sha(browser_source)=='8f7dba48bfe6608620c04ae735d4bc84621498902286ac772572b4ff44d89dd7'
shutil.copyfile(browser_source,downloads/'browser-source.tar.gz')
shutil.copyfile(root/'default/JUMPNBMP.UZE',out/'JUMPNBMP.UZE')
shutil.copyfile(root/'tools/publish_build62.py',out/'publish_build62.py')
for name in ['collect_bounds_measurement.json','source_row_measurement.json','kernel_cleanup_measurement.json','butterfly_measurement.json']:
    shutil.copyfile(root/'tests'/name,out/name)
(downloads/'SHA256SUMS.txt').write_text(''.join(f'{sha(p)}  {p.name}\n' for p in sorted(downloads.iterdir()) if p.is_file() and p.name!='SHA256SUMS.txt'))
manifest={p.relative_to(out).as_posix():sha(p) for p in out.rglob('*') if p.is_file() and p.name!='manifest.json'}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print('PASS build-62 source archive:',len(included),'verified files;', (downloads/'source.tar.gz').stat().st_size,'compressed bytes')
print('ROM:',expected)
