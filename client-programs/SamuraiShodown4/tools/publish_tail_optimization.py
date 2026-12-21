"""Publish the verified full-height worst-scene optimization build, preserving prior ROM."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
names=['adaptive-video','frontend','roster-probe','loading-raster','expanded-performance','package','announcement-performance','raster-active','tail-optimization','deadline-tail','projectile','replay-0-packed-o2','replay-12-packed-o2']

for name in names:
 p=O/(name+'-checks.json');d=json.loads(p.read_text())
 assert d['passed'] and d['rom_sha256']==new,name
 checks[p.name]=sha(p)
tail=json.loads((O/'tail-optimization-checks.json').read_text())
for f,h in tail['evidence_sha256'].items():
 assert sha(O/f)==h,f
 checks[f]=h
# Require current gameplay test provenance.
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
manifest.pop('row_optimization',None)
manifest.update(rom_sha256=new,previous_rom_sha256=old,
 change='Use packed-byte horizontal coordinates in Row/Span, with O2 only for Span. Replay six captured late scenes and retain 118 visible lines.',
 tail_optimization=tail,
 memory=json.loads((O/'memory.json').read_text()),checks_sha256=checks,native_suites=len(native),
 performance=json.loads((O/'expanded-performance-checks.json').read_text())['cases'],
 adaptive_video=json.loads((O/'adaptive-video-checks.json').read_text()),
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/audio.c','fifo_display/bus.c','fifo_display/mixer/stock.s','fifo_display/scanout.s','fifo_display/videoMode.def.h')},
 validation_scope='240 full-height raster entries; exact raster cadence; 360 pixel-compared combat scenes plus 36 projectile scenes; six identical renderer snapshots with matching framebuffer hashes; frontend and five announcements; idle announcement throughput; one-line loading; PackRom dependency/CRC; 32 current native suites with unchanged gameplay source; instruction profiles and 480 traced field deadlines.',
 video_limitations=['Worst observed scenes remain about 30 ms including raster/wait time; samples do not prove full-roster worst-case performance.','Hardware confirmation of the reported blackout remains necessary.'], announcement_performance={k:v for k,v in json.loads((O/'announcement-performance-checks.json').read_text()).items() if k!='samples'})
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=manifest['memory'],performance=manifest['performance']),indent=2))
