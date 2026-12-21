"""Publish verified title modes, local versus, pause menu and KO lettering."""
import hashlib,json,os,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda name:json.loads((O/name).read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=read('published.json');assert previous['rom_sha256']==old
checks={}
for name in ('package','menus','frontend','asm-compositor','raster-active','adaptive-video','expanded-performance'):
 p=O/(name+'-checks.json');d=read(p.name)
 assert d['passed'] and d['rom_sha256']==new,name
 checks[p.name]=sha(p)
art=read('menu-assets-checks.json');assert art['passed'] and art['archive_sha256']==sha(O/'WALK.DAT')
checks['menu-assets-checks.json']=sha(O/'menu-assets-checks.json')
native=[]
for p in O.glob('*checks.json'):
 d=read(p.name)
 if 'fifo_display/game.c' in d.get('sha256',{}):
  assert d['passed'],p.name
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)==34,len(native)
memory=read('memory.json');assert memory['flash_bytes']<=61440 and memory['static_sram_bytes']<4096
summary=dict(passed=True,rom_sha256=new,previous_rom_sha256=old if old!=new else previous['previous_rom_sha256'],
 change='Title SINGLE EASY/MED/HARD, local two-human VERSUS, inert UZENET, Start pause BACK/QUIT, original solid-red KO with striped announcement animation.',
 memory=memory,flash_delta=-24,sram_delta=22,native_suites=len(native),menus=read('menus-checks.json'),assets=art,
 performance=read('expanded-performance-checks.json')['cases'],limitations=['Difficulty adjusts port AI decision cadence; original SNES difficulty tables have not been recovered.','UZENET deliberately has no action.','Short emulator benchmarks are not a full-roster or hardware 60 FPS guarantee.'])
(O/'menus-release-checks.json').write_text(json.dumps(summary,indent=2));checks['menus-release-checks.json']=sha(O/'menus-release-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True)
if old!=new:
 backup=release/('SFA2-'+old[:12]+'.uze')
 if not backup.exists():os.link(target,backup)
 assert sha(backup)==old
 (release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
 temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
 temp.replace(target);assert sha(target)==new
manifest=dict(rom_sha256=new,previous_rom_sha256=summary['previous_rom_sha256'],change=summary['change'],memory=memory,
 menus_release=summary,checks_sha256=checks,native_suites=len(native),performance=summary['performance'],adaptive_video=read('adaptive-video-checks.json'),
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/compositor.s','fifo_display/audio.c','fifo_display/bus.c','fifo_display/mixer/stock.s','fifo_display/scanout.s','fifo_display/videoMode.def.h','fifo_display/frame_budget.h','fifo_display/game.c','fifo_display/game.h','fifo_display/input_queue.h','tools/export_frontend.py','tools/export_menu_ui.py')},
 validation_scope='34 native gameplay suites; physical two-controller menu/combat/pause flow with 12 pixel panels and live stack guard; original announcer/music/loading checks; 24,576 bus guards, 1,200 assembly spans, 5,000 row cases and 2,049 batch cases; full-height raster/audio and representative combat throughput; archive diff and PackRom integrity.',video_limitations=summary['limitations'])
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=memory,performance=summary['performance']),indent=2))
