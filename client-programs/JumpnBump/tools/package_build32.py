"""Package build 32 with matching sources and its measured limitations."""
from pathlib import Path
import hashlib,json,os,shutil,tarfile

root=Path(__file__).resolve().parents[1]
repo=root.parents[1]
uzebox=repo.parent/'uzebox-master'
out=root/'tests/build/release32'
downloads=out/'downloads';downloads.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
expected='25d2b00bfe0da99a98f60ac0e6803c5297fbd6af40044d9fac036a68f5d87e44'
assert json.loads((root/'official-rom.json').read_text())['build']==32
assert sha(root/'default/JUMPNBMP.UZE')==expected
measurement=json.loads((root/'tests/collector_cursor_measurement.json').read_text())
assert measurement['rom_sha256']==expected

def files(base):
    for directory,dirs,names in os.walk(base):
        dirs[:]=[d for d in dirs if d not in {'build','_obj_','.git','__pycache__','node_modules','dep','tmp','cuzebox'}]
        for name in names:
            p=Path(directory)/name
            if p.is_symlink():continue
            if p.suffix.lower() in {'.o','.su','.elf','.hex','.lss','.map','.exe','.dll','.uze','.eep','.db','.sqlite','.so','.a','.zip','.gz','.ncb','.sdf','.pdb','.obj','.lvl','.lib','.suo'}:continue
            if p.name in {'packrom','packromdbg'}:continue
            yield p

with tarfile.open(downloads/'source.tar.gz','w:gz',compresslevel=6) as archive:
    for p in files(root):
        rel=p.relative_to(root)
        if rel.parts[0]=='default' and p.name!='Makefile':continue
        archive.add(p,arcname='uzenet-master/client-programs/JumpnBump/'+rel.as_posix())
    for folder in ['kernel','tools/packrom']:
        for p in files(uzebox/folder):archive.add(p,arcname='uzebox-master/'+p.relative_to(uzebox).as_posix())
    metadata_tool=repo/'uzenet-uzebox-client/tools/uzenet_rom_metadata.py'
    archive.add(metadata_tool,arcname='uzenet-master/'+metadata_tool.relative_to(repo).as_posix())
    for folder in ['custom-firmware/client','custom-firmware/include','custom-firmware/src','custom-firmware/tests']:
        for p in files(repo/folder):
            if p.suffix.lower() in {'.c','.h','.s','.py','.md'}:archive.add(p,arcname='uzenet-master/'+p.relative_to(repo).as_posix())
    for base,prefix in [(repo,'uzenet-master'),(uzebox,'uzebox-master')]:
        for name in ['LICENSE','COPYING']:
            if (base/name).is_file():archive.add(base/name,arcname=prefix+'/'+name)

shutil.copyfile(root/'tests/build/release10/downloads/browser-source.tar.gz',downloads/'browser-source.tar.gz')
notes="""Jump'n Bump UzeNet build 32 (development)

Play: https://uzenet.us/try/
Cartridge: https://uzenet.us/api/roms/25/download
Keep JUMPNBMP.UZE on SD with its asset trailer. Players need matching builds.

Assembly sprite preparation, background/edge work, allocation and material
blitting through build 32. Sorted insertion-pointer reuse reduces collector
work 5.9%, whole guarded local preparation 0.31%. All 44,000 local maximum
36-tile stress updates meet their raster deadline; the two 20,000-case search
minimum margins are 2,511 and 2,413 cycles. All 48,000 local/network completed
scenes pass pixel/HUD/edge checks; 848,554 AVR collector cases pass.

Online timing remains a known limitation: synthetic established-session tests
miss 1,786 host and 1,798 client deadlines out of 2,000 each. Online rendering
can remain choppy. These tests do not establish sustained online 60 Hz.
The SPI scratch/immutable edge-cache overlap found by network testing is fixed.
The optional mask-aware allocator is disabled. The precomputed-union prototype
exceeds flash and is excluded. Physical hardware has not been tested.

Host START begins online with bots; late humans replace bot slots. Original
logo/menu, B jump, foreground masks and rapid respawn protection blink remain.
Audio is 15,180 Hz: 128 KiB through 1 MiB SPI RAM enables SFX only; standard
2 MiB and 4 MiB enables music and SFX.

Browser runtime is unchanged from public build 10, including the JB/1 endpoint.
Hardware needs rebuilt matching custom firmware from these sources; the old
build-1 ESP binary is not matching firmware. No new ESP binary is supplied.

source.tar.gz includes game, assets/conversions, kernel/packrom and firmware
sources. browser-source.tar.gz is the corresponding unchanged GPLv3 browser
source from build 10 (d62c1f2bdced837db42538daf1d9f46cf368f102 plus overlays).
Activate Emscripten and run make TSYS=emscripten in cuzebox-ex to rebuild it.
For the game, build uzebox-master/tools/packrom, then make uzenet in the game
folder's default directory. See README.md, ASSEMBLY_MIGRATION.md,
tests/collector_cursor_measurement.json and network/STREAM.md for details.
"""
(downloads/'README.txt').write_text(notes,encoding='utf-8')
shutil.copyfile(root/'default/JUMPNBMP.UZE',out/'JUMPNBMP.UZE')
shutil.copyfile(root/'tools/publish_build32.py',out/'publish_build32.py')
for name in ['collector_cursor_measurement.json']:
    shutil.copyfile(root/'tests'/name,out/name)
for name in ['motion-browser.json','respawn-browser.json','live-release.json',
             'collect32-final2-build.log','collect32-final-host-tests.log',
             'collect32-final2-unit.log','collect32-final2-opaque-unit.log']:
    shutil.copyfile(root/'tests/build'/name,out/name)
for folder in ['collect32-final2-local','collect32-final2-seed7','collect32-final2-capacity',
               'collect32-final2-host','collect32-final2-client']:
    shutil.copyfile(root/'tests/build'/folder/'results.json',out/(folder+'-results.json'))
(downloads/'SHA256SUMS.txt').write_text(''.join(f'{sha(p)}  {p.name}\n' for p in sorted(downloads.iterdir()) if p.is_file() and p.name!='SHA256SUMS.txt'))
manifest={p.relative_to(out).as_posix():sha(p) for p in out.rglob('*') if p.is_file() and p.name!='manifest.json'}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest,indent=2))
