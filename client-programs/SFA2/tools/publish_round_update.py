"""Publish the tested throw/HUD/timer revision, retaining the previous ROM."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';target=R/'default/SFA2.uze';candidate=O/'SFA2.uze'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
new=sha(candidate);old=sha(target);previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
for name in ('interaction-rendering-checks','command-acquisition-checks','roster-probe-checks','hud-checks','frontend-checks','raster-active-checks','expanded-performance-checks','archive-checks','package-checks','voice-mapping-checks'):
 p=O/(name+'.json');d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==new,name;checks[name]=sha(p)
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.stem]=sha(p)
assert len(native)==31,len(native)
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
temp.replace(target);assert sha(target)==new
manifest=dict(rom_sha256=new,published='default/SFA2.uze',change='Throw entry poses, flipped origins and symmetric release; physical six-button layout; 99-second timeout decisions; 124-line raster and two-line super meters; symmetric scroll quantization; renamed voice events; shared melee scratch',memory=json.loads((O/'memory.json').read_text()),fighters=previous['fighters'],native_suites=len(native),checks_sha256=checks,validation_scope='Final ROM: 31 native suites, 144 throw pairings / 747 source pose samples, 1262 throw/dizzy/KO rendered scenes, 450 combat scenes, command-grab acquisition, HUD, raster timing, front-end audio/loading, performance and package/archive checks.',limitations=['124 visible scanlines, 112 fighting-area rows; still below 60 rendered frames/second in the measured fights.','Timer uses 60 active logical updates per second, not an independently recovered SNES timer.','Eight ambiguously named clips and numbered clips remain unassigned. Existing Dan hurricane1 assignment retained.','Scroll is quantized to two pixels and retains the existing shared floor cutoff.','Throw damage and launch paths retain prior capture-based approximations.'])
(O/'published.json').write_text(json.dumps(manifest,indent=2));print(json.dumps(dict(published=str(target),sha256=new,bytes=target.stat().st_size,memory=manifest['memory']),indent=2))
