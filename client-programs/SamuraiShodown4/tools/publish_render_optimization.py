"""Publish the validated 124-line renderer optimization and retain its predecessor."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
target=R/'default/SFA2.uze';candidate=O/'SFA2.uze'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
new=sha(candidate);old=sha(target)
previous=json.loads((O/'published.json').read_text())
assert previous['rom_sha256']==old
checks={}
for name in ('actor-priority-checks','interaction-rendering-checks','projectile-checks','command-acquisition-checks','roster-probe-checks','hud-checks','frontend-checks','raster-active-checks','blit-checks','expanded-performance-checks','archive-checks','package-checks','voice-mapping-checks'):
 p=O/(name+'.json');d=json.loads(p.read_text())
 assert d['passed'] and d['rom_sha256']==new,name
 checks[name]=sha(p)
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.stem]=sha(p)
assert len(native)==31,len(native)
performance=json.loads((O/'expanded-performance-checks.json').read_text())
assert all(c['render_lines']==124 for c in performance['cases'])
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp)
assert sha(temp)==new
try:temp.replace(target)
except PermissionError:
 # An open emulator can allow writes while denying replacement of its ROM.
 shutil.copyfile(temp,target);assert sha(target)==new;temp.unlink()
assert sha(target)==new
manifest=dict(previous)
manifest.update(rom_sha256=new,previous_rom_sha256=old,
 change='Skip compositor rows outside old/new changed sprite bounds; permit gameplay batches to cross scanout using existing per-transfer SPI guards. Preserve 124 displayed lines and all 112 fighting-area rows.',
 memory=json.loads((O/'memory.json').read_text()),native_suites=len(native),checks_sha256=checks,
 performance=performance['cases'],
 previous_performance=json.loads((R/'build/before-render-optimization/expanded-performance-checks.json').read_text())['cases'],
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/bus.c','fifo_display/scanout.s','fifo_display/videoMode.def.h')},
 validation_scope='Final ROM: overlap, throw/dizzy/KO, projectile, combat, command-grab, HUD, frontend/audio/loading, cycle-level raster and exhaustive blit, archive/package checks. Existing 31 native gameplay suites retain matching source hashes; gameplay sources are unchanged.')
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),sha256=new,memory=manifest['memory'],performance=manifest['performance']),indent=2))
