"""Package the game and the sources required to rebuild this release."""
from pathlib import Path
import hashlib,json,tarfile
root=Path(__file__).resolve().parents[1]
repo=root.parents[1]
uzebox=repo.parent/'uzebox-master'
out=root/'tests/build/release6';out.mkdir(exist_ok=True)
(out/'downloads').mkdir(exist_ok=True)
archive=out/'downloads/source.tar.gz'
seen=set()
def add(t,path,name):
 if path.is_file() and not path.is_symlink() and name not in seen:
  t.add(path,arcname=name,recursive=False);seen.add(name)
with tarfile.open(archive,'w:gz',compresslevel=6) as t:
 for f in root.rglob('*'):
  r=f.relative_to(root)
  if any(x in {'build','__pycache__','.git','node_modules','dep','cuzebox','tmp'} for x in r.parts):continue
  if r.parts[0]=='default' and r.name!='Makefile':continue
  if f.suffix.lower() in {'.o','.su','.elf','.hex','.lss','.map','.exe','.uze','.eep'}:continue
  add(t,f,'uzenet-master/client-programs/JumpnBump/'+r.as_posix())
 for folder in ['kernel','tools/packrom']:
  for f in (uzebox/folder).rglob('*'):
   if any(x in {'build','__pycache__','.git','.obj','obj','bin'} for x in f.relative_to(uzebox).parts):continue
   if f.suffix.lower() in {'.o','.exe','.elf','.hex','.uze','.lvl','.ncb','.sdf','.pdb','.obj','.dll','.a','.lib','.gz','.tgz','.zip','.tar'}:continue
   add(t,f,'uzebox-master/'+f.relative_to(uzebox).as_posix())
 for folder in ['custom-firmware/client','custom-firmware/include','custom-firmware/src','custom-firmware/tests','uzenet-room','uzenet-identity','uzenet-audit','uzenet-common','uzenet-uzebox-client']:
  for f in (repo/folder).rglob('*'):
   if any(x in {'build','__pycache__','.git','node_modules'} for x in f.relative_to(repo).parts):continue
   if f.suffix.lower() not in {'.c','.h','.s','.py'}:continue
   add(t,f,'uzenet-master/'+f.relative_to(repo).as_posix())
 for base,name in [(repo,'uzenet-master'),(uzebox,'uzebox-master')]:
  for filename in ['LICENSE','COPYING']:
   add(t,base/filename,name+'/'+filename)
text="""Jump'n Bump UzeNet build 6 (2026-10-26)

15,180 Hz music and SFX. ADPCM assets decode to SPI RAM PCM at startup;
foreground assembly mixes SFX into the HSync playback ring.
SPI RAM is detected at startup: 128 KiB through 1 MiB use SFX only;
standard 2 MiB and 4 MiB devices enable music and SFX.

Download the cartridge from https://uzenet.us/api/roms/25/download
Keep its name JUMPNBMP.UZE on the SD card. Do not remove its asset trailer.
The browser mounts this same file automatically.
Original native-size logo on black with walking bunny menu cursor.
Startup uses one scanline with a white/red loading progress bar. B returns from a failed
connection to the Local/UzeNet menu. No extra title instructions/status text.
BTN_B or Up to jump, foreground scenery masking,
and 120-tick blinking protection after respawn. Occasional blank fields remain;
this is not a flicker-free build.

Choose Local or UzeNet on the title with arrows and START. Connect the
browser online/as guest before choosing UzeNet. In the waiting area,
START begins with bots filling slots. Late humans replace bots.

Firmware is unchanged from build 1:
https://uzenet.us/downloads/jumpnbump-1/esp8266-uzebox-pa7.zip
That bundle is for the documented ESP8266 WROOM-02 PA7/GPIO0 setup.
Physical Uzebox/ESP audio and multiplayer remain untested.

source.tar.gz contains the game, original MOD/SMP assets, conversions,
required kernel/packrom sources, and networking sources. Use AVR GCC,
make, Python 3/Pillow and ffmpeg with libopenmpt when regenerating assets.
Build packrom with: cd uzebox-master/tools/packrom && make release
Then: cd uzenet-master/client-programs/JumpnBump/default && make uzenet
See the game's README.md for tests, RAM layout and audio details.
"""
(out/'downloads/README.txt').write_text(text)
print('Source files:',len(seen),'archive bytes:',archive.stat().st_size)
