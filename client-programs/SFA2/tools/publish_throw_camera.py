"""Publish throw-origin, inward-movement, and VS-lettering fixes."""
import hashlib,json,os,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda name:json.loads((O/name).read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=read('published.json');assert previous['rom_sha256']==old
checks={}
for name in ('package','interaction-rendering','throw-origin-source','frontend','raster-active','adaptive-video','expanded-performance'):
 p=O/(name+'-checks.json');d=read(p.name)
 assert d['passed'] and d['rom_sha256']==new,name
 checks[p.name]=sha(p)
art=read('versus-art-checks.json')
assert art['passed'] and art['archive_sha256']==sha(O/'WALK.DAT') and art['pages']==169
checks['versus-art-checks.json']=sha(O/'versus-art-checks.json')
native=[]
for p in O.glob('*checks.json'):
 d=read(p.name)
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed'],p.name
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)==33,len(native)
memory=read('memory.json');assert memory['flash_bytes']<=61440 and memory['static_sram_bytes']<4096
summary=dict(passed=True,rom_sha256=new,previous_rom_sha256=old if old!=new else previous['previous_rom_sha256'],
 change='Restore the SNES -128-pixel inverted-victim origin; allow held inward movement beyond the ordinary separation limit; use the original large italic name font in red and a white VS on every versus page.',
 memory=memory,flash_added=memory['flash_bytes']-61280,
 interaction_rendering=read('interaction-rendering-checks.json'),throw_source=read('throw-origin-source-checks.json'),
 held_movement_cases=52,versus_art=art,performance=read('expanded-performance-checks.json')['cases'],native_suites=len(native))
(O/'throw-camera-checks.json').write_text(json.dumps(summary,indent=2));checks['throw-camera-checks.json']=sha(O/'throw-camera-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True)
if old!=new:
 backup=release/('SFA2-'+old[:12]+'.uze')
 if not backup.exists():os.link(target,backup)
 assert sha(backup)==old
 (release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
 temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
 temp.replace(target);assert sha(target)==new
manifest=dict(previous)
for key in ('publication_window','announcement_performance'):manifest.pop(key,None)
manifest.update(rom_sha256=new,previous_rom_sha256=summary['previous_rom_sha256'],change=summary['change'],
 throw_camera=summary,memory=memory,checks_sha256=checks,native_suites=len(native),performance=summary['performance'],adaptive_video=read('adaptive-video-checks.json'),
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/compositor.s','fifo_display/audio.c','fifo_display/bus.c','fifo_display/mixer/stock.s','fifo_display/scanout.s','fifo_display/videoMode.def.h','fifo_display/frame_budget.h','fifo_display/game.c','fifo_display/game.h','tools/export_frontend.py')},
 validation_scope='1,233 live throw/dizzy/KO pixel comparisons, including both vanished Zangief poses in both directions; 14 original OAM origin comparisons; 52 held-input camera-edge cases; 33 rebuilt native suites; all 169 VS pages checked for colors and bounds; frontend, raster/audio, full-height combat timing, throughput, and PackRom package checks.',
 video_limitations=['Short emulator benchmarks do not establish a full-roster or hardware 60 FPS guarantee.'])
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=memory,performance=summary['performance']),indent=2))
