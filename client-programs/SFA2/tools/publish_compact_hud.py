"""Publish the six-row HUD and attached throw-victim floor clipping."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
target=R/'default/SFA2.uze';candidate=O/'SFA2.uze'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
new=sha(candidate);old=sha(target);previous=json.loads((O/'published.json').read_text())
assert previous['rom_sha256']==old
checks={}
for name in ('interaction-rendering-checks','roster-probe-checks','hud-checks','hud-cost-checks','frontend-checks','raster-active-checks','blit-checks','expanded-performance-checks','archive-checks','package-checks','voice-mapping-checks','super-color-checks','palette-reallocation-checks','sagat-escape-source-checks','compact-menu-checks'):
 p=O/(name+'.json');d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==new,name;checks[name]=sha(p)
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.stem]=sha(p)
assert len(native)==31,len(native)
performance=json.loads((O/'expanded-performance-checks.json').read_text())['cases']
assert all(c['render_lines']==118 for c in performance)
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
try:temp.replace(target)
except PermissionError:
 shutil.copyfile(temp,target);assert sha(target)==new;temp.unlink()
assert sha(target)==new
manifest=dict(previous)
manifest.update(rom_sha256=new,previous_rom_sha256=old,
 change='118-line scanout preserving 112 playfield rows; nameless three-row red-on-white life bars and two-row red-on-white super meters; no runtime HUD template reads; freed yellow palette slot; floor clipping for attached throw victims including flipped poses',
 memory=json.loads((O/'memory.json').read_text()),native_suites=len(native),checks_sha256=checks,
 performance=performance,previous_performance=previous['performance'],
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/bus.c','fifo_display/scanout.s','fifo_display/videoMode.def.h')},
 validation_scope='Final ROM: HUD pixels and four-phase cadence, HUD timing, 360 combat scenes, throw/dizzy/KO rendering, frontend/audio/loading, raster/blit, palette, source Sagat escape and archive/package checks; 31 existing native gameplay suites verified against unchanged source hashes.',
 hud_cost=json.loads((O/'hud-cost-checks.json').read_text())['minimum_elapsed_ms'])
manifest['visible_height']=118
manifest['hud_visible_lines']=6
manifest['limitations']=[s.replace('124 visible scanlines','118 visible scanlines') if s!='Throw damage and launch paths retain prior capture-based approximations.' else 'Sagat early throw escape uses its captured timing, damage and launch; other normal-throw escape rules remain approximate.' for s in manifest['limitations']]
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),sha256=new,memory=manifest['memory'],performance=performance,hud_cost=manifest['hud_cost']),indent=2))
