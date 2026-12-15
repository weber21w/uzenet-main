"""Package the exact game and browser candidate with corresponding sources."""
from pathlib import Path
import hashlib,json,os,shutil,tarfile

root=Path(__file__).resolve().parents[1]
repo=root.parents[1]
uzebox=repo.parent/'uzebox-master'
out=root/'tests/build/release10'
downloads=out/'downloads';downloads.mkdir(exist_ok=True)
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

with tarfile.open(downloads/'browser-source.tar.gz','w:gz',compresslevel=6) as archive:
    for p in files(source):archive.add(p,arcname='cuzebox-ex/'+p.relative_to(source).as_posix())
    for p in files(repo/'uzenet-browser/bootloader5'):
        archive.add(p,arcname='uzenet-browser/bootloader5/'+p.relative_to(repo/'uzenet-browser/bootloader5').as_posix())

notes="""Jump'n Bump UzeNet build 10

Cartridge: https://uzenet.us/api/roms/25/download
Play: https://uzenet.us/try/
Keep JUMPNBMP.UZE on SD with its asset trailer.

Includes gameplay assembly from builds 8/9, field-driven full-duplex state
streaming, immediate received positions without interpolation, 64-byte UART
rings, HSync receive backpressure and assembly SPI block transfers.
Host START begins with bots; late humans replace bots during the match.
Original logo/menu, BTN_B jump, foreground masks and respawn blinking remain.
Audio remains 15,180 Hz: 128 KiB through 1 MiB SPI RAM enables SFX only;
standard 2 MiB and 4 MiB enables music and SFX.

This is a development release. Portable transport tests deliver 60 Hz with
two/four players, but measured browser gameplay still misses that target:
the latest isolated run measured 45.35 host steps/s and 38.43-40.29 updates/s
per rabbit. Occasional blank fields and startup audio underruns remain.
Physical Uzebox/ESP gameplay is untested.

The browser includes the matching JB/1 endpoint. Hardware requires rebuilding
the included custom firmware changes; the old build-1 ESP binary is NOT a
matching firmware for build 10. No new hardware binary is supplied here.
Players need matching game builds. Legacy rooms are isolated by match options.

source.tar.gz includes game, assets/conversions, kernel/packrom and firmware
sources. browser-source.tar.gz is the exact corresponding GPLv3 emulator
source, based on d62c1f2bdced837db42538daf1d9f46cf368f102 with overlays.
Activate Emscripten and run make TSYS=emscripten in cuzebox-ex to rebuild.
For the game, build uzebox-master/tools/packrom, then make uzenet in the
game's default directory. See README.md and network/STREAM.md for details.
"""
(downloads/'README.txt').write_text(notes,encoding='utf-8')
shutil.copyfile(root/'default/JUMPNBMP.UZE',out/'JUMPNBMP.UZE')
shutil.copyfile(root/'tests/build/stream-rate.json',out/'stream-rate.json')
for name in ['stream-host.log','stream-audio.log','stream-endpoint.log','stream-build.log']:
    shutil.copyfile(root/'tests/build'/name,out/name)
wasm='cuzebox-jnb10.wasm'
shutil.copyfile(source/'_obj_/emscripten/cuzebox.wasm',out/wasm)
js=(source/'_obj_/emscripten/cuzebox.js').read_text(encoding='utf-8')
assert 'cuzebox.wasm' in js
(out/'cuzebox-jnb10.js').write_text(js.replace('cuzebox.wasm',wasm),encoding='utf-8')
manifest={p.relative_to(out).as_posix():sha(p) for p in out.rglob('*') if p.is_file() and p.name not in {'manifest.json','public-source-before.tar.gz','index-before.html','build-before.json','browser-build.log','package.log','firmware-check.log'}}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest,indent=2))
