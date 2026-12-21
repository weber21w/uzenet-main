"""Publish only the verified thirteen-fighter build; retain the prior ROM."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
for name in ('dhalsim-menu-checks','roster-probe-checks','frontend-checks','staged-loading-checks','loader-checks','loading-raster-checks','raster-active-checks','blit-checks','expanded-performance-checks','archive-checks','package-checks','voice-mapping-checks','super-color-checks','portrait-checks'):
 p=O/(name+'.json');d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==new,name;checks[name]=sha(p)
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.stem]=sha(p)
assert len(native)==32,len(native)
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
try:temp.replace(target)
except PermissionError:shutil.copyfile(temp,target);assert sha(target)==new;temp.unlink()
assert sha(target)==new
manifest=dict(previous)
manifest.update(rom_sha256=new,previous_rom_sha256=old,change='Playable Dhalsim with original poses and captured normal/special timelines; corrected Zangief portraits; white selection text, no instruction labels, red/white cursor; one-line byte-progress loader; dizzy vulnerability restored.',memory=json.loads((O/'memory.json').read_text()),native_suites=len(native),checks_sha256=checks,performance=json.loads((O/'expanded-performance-checks.json').read_text())['cases'],previous_performance=previous['performance'],renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/bus.c','fifo_display/scanout.s','fifo_display/videoMode.def.h')},validation_scope='32 native suites; 38 Dhalsim commands/animations, 52 dizzy-hit cases, 270 pixel-compared combat scenes, 120 selection scenes, progressive loading, cache reuse, small-RAM errors, frontend audio and raster checks.')
manifest['limitations']+=['Dhalsim voices unavailable; music track 10 remains provisional.','Dhalsim flame effects reuse compact Yoga Fire art; exact original targeting and projectile phases remain incomplete.','Dizzy sequence fighters use idle hurtboxes.']
manifest['loading_scanlines']=1;manifest['fighter_count']=13
(O/'published.json').write_text(json.dumps(manifest,indent=2));print(json.dumps(dict(published=str(target),sha256=new,native_suites=len(native),memory=manifest['memory']),indent=2))
