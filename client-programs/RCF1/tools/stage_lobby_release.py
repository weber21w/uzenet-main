"""Source-only staging archive. No deployment, keys, credentials or SDK cache."""
from pathlib import Path
import tarfile
R=Path(__file__).resolve().parents[1];U=R.parents[1];Z=U.parent/'uzebox-master'
out=R/'build/lobby-release-source.tar.gz'
files=set()
def add(root,patterns,recursive=False):
 for pattern in patterns:
  files.update(p for p in (root.rglob(pattern) if recursive else root.glob(pattern)) if p.is_file())
add(R,['*.c','*.h','*.s','*.ld','*.properties','*.json','README.md'])
add(R,['UART_CADENCE_BUILD17.md','SNAPSHOT_STREAM_BUILD18.md'])
files.add(R/'default/Makefile')
add(R/'assets',['*.c','*.h','*.inc','*.bin','*.json','*.raw','*.png'])
add(R/'assets/normalized_tracks',['*.png'])
add(R/'audio',['*.c','*.h','*.s','*.json','title.ad4'])
add(R/'audio',['*.mp3','*.wav'])
add(R/'videoModeRcProAm',['*.c','*.h','*.s','*.inc'])
add(R/'scanlineMixer',['*.s','*.inc'],True)
add(R/'tools',['*.py','*.c','*.js'])
add(R/'tools/nes_equiv/shim',['*.h'],True)
add(R/'tools/nes_equiv',['*.c'])
add(R/'tools/ai_sim',['*.c','*.py','Makefile.txt'])
files.add(U/'custom-firmware/upstream.lock.json')
add(U/'custom-firmware',['*.md'])
files.add(U/'uzenet-uzebox-client/uzenet_rom_identity.h')
files.add(U/'uzenet-uzebox-client/tools/uzenet_rom_metadata.py')
add(U/'uzenet-browser',['*.c','*.h','*.inc','*.py','*.md','Makefile'])
add(Z/'kernel',['*.c','*.h','*.s','*.inc'])
add(Z/'kernel/petitfatfs',['*.c','*.h'])
files.add(Z/'bin/packrom')
for folder in ['include','src','server','tests','client','firmware','tools']:
 add(U/'custom-firmware'/folder,['*.c','*.h','*.inc','*.S','*.s','*.py','*.md','*.json','Kconfig','*.defaults'],True)
for folder in ['uzenet-room','uzenet-identity','uzenet-audit']:
 add(U/folder,['*.c','*.h','*.py','*.md','Makefile'])
with tarfile.open(out,'w:gz') as tar:
 for p in sorted(files):
  def mode(info):
   if p==Z/'bin/packrom':info.mode=0o755
   return info
  tar.add(p,arcname=str(p.relative_to(U.parent)).replace('\\','/'),recursive=False,filter=mode)
print(out, out.stat().st_size, 'bytes;',len(files),'source/assets files')
