"""Publish the validated shared-register/SPI pipeline, preserving the prior ROM."""
import hashlib,json,os,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
names=['adaptive-video','frontend','roster-probe','loading-raster','expanded-performance','package',
 'announcement-performance','raster-active','projectile','asm-compositor','pipeline-optimization',
 'deadline-pipeline','replay-pipeline','replay-0-pipeline','replay-12-pipeline']
for name in names:
 p=O/(name+'-checks.json');d=json.loads(p.read_text())
 assert d['passed'] and d['rom_sha256']==new,name
 checks[p.name]=sha(p)
measurements=json.loads((O/'pipeline-optimization-checks.json').read_text())
assert old in (new,measurements['previous_rom_sha256'])
for f,h in measurements['evidence_sha256'].items():
 assert sha(O/f)==h,f
 checks[f]=h
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed'],p.name
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)==32,len(native)
release=R/'build/releases';release.mkdir(exist_ok=True)
if old!=new:
 backup=release/('SFA2-'+old[:12]+'.uze')
 if not backup.exists():
  if shutil.disk_usage(R).free>candidate.stat().st_size*2+8*1024*1024:shutil.copy2(target,backup)
  else:os.link(target,backup)
 assert sha(backup)==old
 (release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
 temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
 temp.replace(target);assert sha(target)==new
manifest=dict(previous)
for k in ('flat_scroll_performance','row_optimization','tail_optimization','asm_optimization'):manifest.pop(k,None)
manifest.update(rom_sha256=new,previous_rom_sha256=old if old!=new else previous['previous_rom_sha256'],
 change='Shared Row/Span register convention and sprite preparation overlapped with background SPI reads. Full 118-line raster; unchanged assets, gameplay and audio.',
 pipeline_optimization=measurements,memory=json.loads((O/'memory.json').read_text()),checks_sha256=checks,native_suites=len(native),
 performance=json.loads((O/'expanded-performance-checks.json').read_text())['cases'],
 adaptive_video=json.loads((O/'adaptive-video-checks.json').read_text()),
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/compositor.s','fifo_display/audio.c','fifo_display/bus.c','fifo_display/mixer/stock.s','fifo_display/scanout.s','fifo_display/videoMode.def.h')},
 validation_scope='18,432 linked SPI guard cases; 1,200 linked Span pixel/ABI/transaction cases including 300 transfer-threshold cases; 5,000 linked Row interval/ABI cases; 360 live reference-composed combat scenes and 36 projectile scenes; six identical late-scene replays for each optimization stage; frontend, announcements and one-line loading; exact 118-line raster cadence and audio/SPI deadlines; PackRom dependency/CRC; 32 unchanged native gameplay suites; 480 live traced field deadlines.',
 video_limitations=['One repeated field remains in each 240-field trace; longest scenes are 25.66/26.13 ms including interrupts and waits. This is not a full-roster 60 FPS bound.','Real-hardware performance remains to be confirmed.'],
 announcement_performance={k:v for k,v in json.loads((O/'announcement-performance-checks.json').read_text()).items() if k!='samples'})
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=manifest['memory'],performance=manifest['performance']),indent=2))
