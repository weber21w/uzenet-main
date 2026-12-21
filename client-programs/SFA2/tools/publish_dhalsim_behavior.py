"""Publish the verified targeting/projectile build and retain the previous ROM."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=json.loads((O/'published.json').read_text());assert previous['rom_sha256']==old
checks={}
for name in ('roster-probe','frontend','staged-loading','loader','loading-raster','raster-active','expanded-performance','archive','package','scroll-cost'):
 p=O/(name+'-checks.json');d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==new,name;checks[p.stem]=sha(p)
source=json.loads((O/'dhalsim-source-checks.json').read_text());assert source['passed']
for path,h in source['source_sha256'].items():assert sha(R/path)==h,path
assert sha(R/'build/recovered-combat/dhalsim.bin')==source['export_sha256']
checks['dhalsim-source-checks']=sha(O/'dhalsim-source-checks.json')
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed'],p.name
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.stem]=sha(p)
assert len(native)==32,len(native)
flat=json.loads((O/'flat-scroll-performance-checks.json').read_text());assert flat['passed'] and flat['rom_sha256']==sha(O/'flat-scroll-test.uze')
baseline=bytearray(candidate.read_bytes());variant=bytearray((O/'flat-scroll-test.uze').read_bytes())
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
assert variant[512+sym['RowCamera']:514+sym['RowCamera']]==b'\x08\x95'
variant[512+sym['RowCamera']:514+sym['RowCamera']]=baseline[512+sym['RowCamera']:514+sym['RowCamera']];variant[334:338]=baseline[334:338]
assert baseline==variant
checks['flat-scroll-performance-checks']=sha(O/'flat-scroll-performance-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True);backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
try:temp.replace(target)
except PermissionError:shutil.copyfile(temp,target);assert sha(target)==new;temp.unlink()
assert sha(target)==new
manifest=dict(previous)
manifest.update(rom_sha256=new,previous_rom_sha256=old,change='Original target-relative Dhalsim teleports; dynamic Yoga Fire/Flame/Blast collision, speed and lifetime; connected Flame recovery; victory-entry win markers; SPI-resident music and loading directories with foreground-only reads.',memory=json.loads((O/'memory.json').read_text()),native_suites=len(native),checks_sha256=checks,performance=json.loads((O/'expanded-performance-checks.json').read_text())['cases'],flat_scroll_performance=flat['cases'],renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/audio.c','fifo_display/bus.c','fifo_display/mixer/stock.s','fifo_display/scanout.s','fifo_display/videoMode.def.h')},validation_scope='32 native suites, 8 source teleport velocities, 473 source projectile records, mirrored Inferno 3/8/13 hits, 270 pixel-compared combat scenes, frontend music transitions, staged loading, small-RAM errors, exact raster cadence, matched scroll A/B.')
manifest['limitations']=[x for x in previous['limitations'] if 'Dhalsim flame effects' not in x]+source['limitations']
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=manifest['memory'],performance=manifest['performance'],flat_scroll_performance=manifest['flat_scroll_performance']),indent=2))
