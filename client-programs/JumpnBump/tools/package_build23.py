"""Package the exact game and browser candidate with corresponding sources."""
from pathlib import Path
import hashlib,json,os,shutil,tarfile

root=Path(__file__).resolve().parents[1]
repo=root.parents[1]
uzebox=repo.parent/'uzebox-master'
out=root/'tests/build/release23'
downloads=out/'downloads';downloads.mkdir(parents=True,exist_ok=True)
source=root/'tests/build/stream-browser-source'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()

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
    for folder in ['custom-firmware/client','custom-firmware/include','custom-firmware/src','custom-firmware/tests']:
        for p in files(repo/folder):
            if p.suffix.lower() in {'.c','.h','.s','.py','.md'}:archive.add(p,arcname='uzenet-master/'+p.relative_to(repo).as_posix())
    for base,prefix in [(repo,'uzenet-master'),(uzebox,'uzebox-master')]:
        for name in ['LICENSE','COPYING']:
            if (base/name).is_file():archive.add(base/name,arcname=prefix+'/'+name)

shutil.copyfile(root/'tests/build/release10/downloads/browser-source.tar.gz',downloads/'browser-source.tar.gz')

notes="""Jump'n Bump UzeNet build 23 (development)

Play: https://uzenet.us/try/
Cartridge: https://uzenet.us/api/roms/25/download
Keep JUMPNBMP.UZE on SD with its asset trailer. Players need matching builds.

Includes assembly gameplay, bot logic, collision traversal, player/event/input
updates, camera coordinates/focus and the spring VRAM writer through build 23.
The controlled four-rabbit spring fixture has 0 black fields in 4,000, compared
with 62/4,000 in build 20. It completes 4,000 game updates and has no audio
underruns. This fixture does not establish flicker-free ordinary gameplay or
sustained 60 Hz in every situation. The latest local browser movement check
had 15/15 visible samples. Physical hardware has not been tested.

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
folder's default directory. See README.md, ASSEMBLY_MIGRATION.md and
network/STREAM.md for details and test reproduction.
"""
(downloads/'README.txt').write_text(notes,encoding='utf-8')
shutil.copyfile(root/'default/JUMPNBMP.UZE',out/'JUMPNBMP.UZE')
for name in ['focus23-host.log','focus23-build.log','focus23-unit.log','focus23-camera.log','focus23-browser.log','focus23-stress.log']:
    shutil.copyfile(root/'tests/build'/name,out/name)
for folder in ['camera-focus','camera','spring-stress']:
    shutil.copyfile(root/'tests/build'/folder/'results.json',out/(folder+'-results.json'))
manifest={p.relative_to(out).as_posix():sha(p) for p in out.rglob('*') if p.is_file() and p.name not in {'manifest.json','public-source-before.tar.gz','index-before.html','build-before.json','browser-build.log','package.log','firmware-check.log'}}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest,indent=2))
