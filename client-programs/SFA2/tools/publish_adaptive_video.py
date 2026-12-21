"""Publish the verified adaptive raster/audio-start build, preserving prior ROM."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
names=['adaptive-video','frontend','roster-probe','loading-raster','expanded-performance','package']
names += ['raster-'+mode+suffix for mode in ('active','idle','empty','active-pending') for suffix in ('','-short')]
for name in names:
 p=O/(name+'-checks.json');d=json.loads(p.read_text())
 assert d['passed'] and d['rom_sha256']==new,name
 checks[p.name]=sha(p)
# Gameplay source was unchanged; retain native test provenance only if hashes match.
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed'],p.name
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)==32,len(native)
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
temp.replace(target);assert sha(target)==new
manifest=dict(previous)
manifest.pop('flat_scroll_performance',None)
manifest.update(rom_sha256=new,previous_rom_sha256=old,
 change='Adaptive 118/104-line combat raster; restore full height only after completion and outside the previous raster tail; interrupt-safe SFX/announcer publication.',
 memory=json.loads((O/'memory.json').read_text()),checks_sha256=checks,native_suites=len(native),
 performance=json.loads((O/'expanded-performance-checks.json').read_text())['cases'],
 adaptive_video=json.loads((O/'adaptive-video-checks.json').read_text()),
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/audio.c','fifo_display/bus.c','fifo_display/mixer/stock.s','fifo_display/scanout.s','fifo_display/videoMode.def.h')},
 validation_scope='240 raster entries with exact field cadence; eight height/audio raster cases; 270 pixel-compared combat scenes; frontend and five announcer calls; one-line loading; PackRom dependency/CRC; 32 existing native suites with unchanged source hashes.',
 video_limitations=['Short fields crop 14 bottom rows, including any pose pixels below the nominal floor.','Announcement sync hazard removed; reported display blackout needs hardware confirmation.'])
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=manifest['memory'],performance=manifest['performance']),indent=2))
