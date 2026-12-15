"""Package the restored SPI release with private kernel, assembly and provenance."""
from pathlib import Path
import hashlib, json, os, shutil, tarfile

root = Path(__file__).resolve().parents[1]
repo = root.parents[1]
uzebox = repo.parent / 'uzebox-master'
out = root / 'tests/build/release57'
downloads = out / 'downloads'
downloads.mkdir(parents=True, exist_ok=True)
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
expected = '47ea47d3f862e97a5665910ba9e27f7cfa14ce3b698360c182437096719af7aa'
assert json.loads((root / 'official-rom.json').read_text())['build'] == 57
assert sha(root / 'default/JUMPNBMP.UZE') == expected
restore = json.loads((root / 'tests/spi_hardware_restore.json').read_text())
assert restore['rom_sha256'] == expected and restore['candidate_spi_cases'] == 29216
assert restore['program_byte_identical_to_build55_except_release_metadata']
assert restore['production_link_audit']['passed']
host = json.loads((root / 'tests/build/cuex-current-host57/results.json').read_text())
spi = json.loads((root / 'tests/build/cuex-current-spi57/results.json').read_text())
assert host['passed'] and host['late'] == 0 and host['attempts'] == 512
assert host['rom_sha256'] == expected and host['cuex']['uses_current_checkout']
assert spi['passed'] and spi['cases'] == 7304 and spi['cuex']['uses_current_checkout']
checks = (root / 'tests/build/publish57-checks.log').read_text()
assert 'PASS full build-55 executable/data' in checks and 'PASS memory:' in checks
browser = {}
for name in ['motion-browser', 'respawn-browser']:
    data = json.loads((root / ('tests/build/' + name + '.json')).read_text())
    assert data['passed'] and data['rom_sha256'] == expected, name
    browser[name] = data
    shutil.copyfile(root / ('tests/build/' + name + '.json'), out / (name + '.json'))
validation = {'build': 57, 'rom_sha256': expected, 'passed': True,
              'spi_cases': 29216, 'current_cuex_spi_cases': 7304,
              'current_cuex_host_updates': 512, 'current_cuex_host_misses': 0,
              'local_browser_checks': list(browser),
              'known_live_online_startup_error': 'E1 / invalid request 248; no successful live startup or late join established',
              'hardware_certified': False}
(out / 'validation.json').write_text(json.dumps(validation, indent=2) + '\n')
notes = """Jump'n Bump UzeNet build 57 (development), 2026-10-30

Play: https://uzenet.us/try/
Cartridge: https://uzenet.us/api/roms/25/download
ROM SHA256: 47ea47d3f862e97a5665910ba9e27f7cfa14ce3b698360c182437096719af7aa
Keep the complete JUMPNBMP.UZE on SD, including its asset trailer.
All players must use matching builds.

Production builds directly from native AVR assembly, including a private kernel
and eight-bit controller reader. Some assembly is compiler-derived baseline
code; converting it did not itself establish a speed gain.
SPI writes and final CS hold retain the previous 17-cycle timing. Build 56's
16-cycle variant is withdrawn and is not included as a deployable ROM.

Checks: 29,216 SPI cases across two RAM capacities with/without timer interrupts;
native link, raster timing and memory checks; program/data and SD/audio bundle
equivalent to build 55 except release metadata. Fresh current-CUEX checks pass
7,304 SPI cases and 512 maximum-load host updates with zero deadline misses.
The historical equivalent build-55 scene sweep covered 70,000 updates with
zero misses on its cached core. These are emulator results, not hardware
certification or a claim of sustained real-room online 60 Hz.
Current-core source paths/hashes: tests/cuex_source_audit.json and the bundled
cuex-current-host57 / cuex-current-spi57 results. Browser controls and respawn
checks pass on the public browser runtime, whose jnb10 assets are unchanged.

KNOWN ISSUE: real-room online startup previously produced LINK ERROR E1 /
invalid request 248 at the first host frame. This release does not fix it.
Successful live startup and late human joining are not established for build 57.
Local play, LOCAL/UZENET menu, B jump, foreground masks, and rapid protection
blink remain. Audio is 15,180 Hz; 128 KiB through 1 MiB RAM gives SFX only,
and supported 2/4 MiB RAM gives music plus SFX.
Hardware requires matching rebuilt custom firmware; no new ESP binary is supplied.

source.tar.gz contains the game, private kernel/, assembly/, generated assets,
conversion/build scripts, firmware sources, packrom sources, and test provenance.
Use AVR GCC 7.3.0, Python 3 and GNU make. Build uzebox-master/tools/packrom and
install it at uzebox-master/bin/packrom, then run make in the game's default/.
The canonical production profile uses JNB_ALL_ASM=1 and the private kernel.
See README.md and ASSEMBLY_MIGRATION.md; historical publication statements in
those documents describe the state when the measurements were made.
browser-source.tar.gz is the corresponding unchanged public jnb10 browser source.
No claim is made that the public browser runs the current native CUEX checkout.
"""
(downloads / 'README.txt').write_text(notes, encoding='utf-8')

skip_dirs = {'build', '_obj_', '.git', '__pycache__', 'node_modules', 'dep', 'tmp', 'cuzebox'}
skip_ext = {'.o', '.su', '.elf', '.hex', '.lss', '.map', '.exe', '.dll', '.uze', '.eep',
            '.db', '.sqlite', '.so', '.a', '.zip', '.gz', '.ncb', '.sdf', '.pdb', '.obj', '.lvl', '.lib', '.suo'}
def files(base):
    for directory, dirs, names in os.walk(base):
        dirs[:] = sorted(d for d in dirs if d not in skip_dirs)
        for name in sorted(names):
            p = Path(directory) / name
            if p.is_symlink() or p.suffix.lower() in skip_ext or p.name in {'packrom', 'packromdbg'}:
                continue
            yield p

included = {}
with tarfile.open(downloads / 'source.tar.gz', 'w:gz', compresslevel=6) as archive:
    def add(p, name):
        assert name not in included, name
        included[name] = sha(p)
        archive.add(p, arcname=name, recursive=False)
    prefix = 'uzenet-master/client-programs/JumpnBump/'
    for p in files(root):
        rel = p.relative_to(root)
        if rel.parts[0] == 'default' and p.name != 'Makefile':
            continue
        add(p, prefix + rel.as_posix())
    for folder in ['tools/packrom']:
        for p in files(uzebox / folder):
            add(p, 'uzebox-master/' + p.relative_to(uzebox).as_posix())
    tool = repo / 'uzenet-uzebox-client/tools/uzenet_rom_metadata.py'
    add(tool, 'uzenet-master/' + tool.relative_to(repo).as_posix())
    for folder in ['custom-firmware/client', 'custom-firmware/include', 'custom-firmware/src', 'custom-firmware/tests']:
        for p in files(repo / folder):
            if p.suffix.lower() in {'.c', '.h', '.s', '.py', '.md'}:
                add(p, 'uzenet-master/' + p.relative_to(repo).as_posix())
    for base, top in [(repo, 'uzenet-master'), (uzebox, 'uzebox-master')]:
        for name in ['LICENSE', 'COPYING']:
            if (base / name).is_file():
                add(base / name, top + '/' + name)
with tarfile.open(downloads / 'source.tar.gz', 'r:gz') as archive:
    for entry in archive:
        assert entry.isfile()
        assert hashlib.sha256(archive.extractfile(entry).read()).hexdigest() == included[entry.name]
for name in ['kernel/controllers8.S', 'kernel/spiram.s', 'assembly/game.s', 'assembly/support.s',
             'assembly/production.mk', 'assembly/BASELINE.json', 'tools/cuex_source.py', 'default/Makefile']:
    assert prefix + name in included, name
(out / 'source-manifest.json').write_text(json.dumps(included, indent=2) + '\n')
shutil.copyfile(root / 'tests/build/release10/downloads/browser-source.tar.gz', downloads / 'browser-source.tar.gz')
shutil.copyfile(root / 'default/JUMPNBMP.UZE', out / 'JUMPNBMP.UZE')
shutil.copyfile(root / 'tools/publish_build57.py', out / 'publish_build57.py')
for name in ['spi_hardware_restore.json', 'cuex_source_audit.json', 'native_assembly_measurement.json']:
    shutil.copyfile(root / 'tests' / name, out / name)
for folder in ['cuex-current-host57', 'cuex-current-spi57']:
    shutil.copyfile(root / 'tests/build' / folder / 'results.json', out / (folder + '-results.json'))
shutil.copyfile(root / 'tests/build/publish57-checks.log', out / 'checks.log')
(downloads / 'SHA256SUMS.txt').write_text(''.join(f'{sha(p)}  {p.name}\n' for p in sorted(downloads.iterdir()) if p.is_file() and p.name != 'SHA256SUMS.txt'))
manifest = {p.relative_to(out).as_posix(): sha(p) for p in out.rglob('*') if p.is_file() and p.name != 'manifest.json'}
(out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
print('PASS source archive verified:', len(included), 'files;', (downloads / 'source.tar.gz').stat().st_size, 'compressed bytes')
print(json.dumps(manifest, indent=2))
