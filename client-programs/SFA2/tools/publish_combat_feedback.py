"""Publish the verified two-fighter SFX/meter/projectile feedback build."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda n:json.loads((O/n).read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=read('published.json');assert previous['rom_sha256']==old
checks={}
for name in ('package','announcer','staged-loading','frontend','menus','result-audio','loading-raster','raster-active','raster-empty','raster-idle','raster-active-pending','asm-compositor','adaptive-video','expanded-performance','dual-performance','combat-feedback','projectile','three-mixer','audio-stream'):
 p=O/(name+'-checks.json');d=read(p.name)
 assert d['passed'] and d['rom_sha256']==new,(name,d.get('rom_sha256'),new)
 checks[p.name]=sha(p)
assert read('announcer-checks.json')['archive_sha256']==sha(O/'WALK.DAT')
native=[]
for p in O.glob('*checks.json'):
 d=read(p.name)
 if 'fifo_display/game.c' in d.get('sha256',{}) or p.name=='announcer-event-checks.json':
  assert d['passed'],p.name
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  if p.name!='announcer-event-checks.json':native.append(p.name)
  checks[p.name]=sha(p)
assert len(native)==35,len(native)
speed=read('projectile-speed-checks.json');assert speed['passed']
for f,h in speed['source_sha256'].items():assert sha(R/f)==h
checks['projectile-speed-checks.json']=sha(O/'projectile-speed-checks.json')
memory=read('memory.json');assert memory['flash_bytes']<=61440 and memory['static_sram_bytes']<4096
summary=dict(passed=True,rom_sha256=new,previous_rom_sha256=old if old!=new else previous['previous_rom_sha256'],
 change='Independent fighter SFX lanes; damage-fill life bars, level flash/sample, contact/block/dizzy/charge/super-KO feedback, restored KO radial backdrop, hit-count projectile clashes and stronger Hadouken outlines.',
 memory=memory,native_suites=len(native),loading=read('staged-loading-checks.json'),audio=read('announcer-checks.json'),results=read('result-audio-checks.json'),
 performance=read('expanded-performance-checks.json')['cases'],dual_performance=read('dual-performance-checks.json')['cases'],
 limitations=['Representative emulator scenes are not a full-roster/hardware 60 FPS guarantee.',
 'Charge begins before the voice, which takes over at pause exit; exact original sound scheduling has not been recovered.',
 'The KO backdrop restores the earlier authored radial image with two palette phases for one second, not exact SNES KO art/timing.',
 'Misc samples use the existing lossy 2-bit codec; the high-pitched level chime has lower measured fidelity than speech.',
 'Clash hit counts are implemented; exact original clash distances and projectile-specific cooldowns remain approximations.'])
(O/'combat-feedback-release-checks.json').write_text(json.dumps(summary,indent=2));checks['combat-feedback-release-checks.json']=sha(O/'combat-feedback-release-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True)
if old!=new:
 backup=release/('SFA2-'+old[:12]+'.uze')
 if not backup.exists():shutil.copy2(target,backup)
 assert sha(backup)==old
 (release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
 temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
 temp.replace(target);assert sha(target)==new
sources=set(previous['renderer_sha256'])|{'fifo_display/audio_stream.h','fifo_display/mixer/three.s','fifo_display/mixer/generated/three_luts.inc','fifo_display/scanout.s','tools/build_three_luts.py','tools/projectile_visibility.py','tools/export_walk.py','tools/export_announcer_bank.py','tools/build_fifo.py','tools/relink_fifo.py','assets/effects/super-ko.bin'}
manifest=dict(rom_sha256=new,previous_rom_sha256=summary['previous_rom_sha256'],change=summary['change'],memory=memory,
 combat_feedback_release=summary,checks_sha256=checks,native_suites=len(native),performance=summary['performance'],dual_performance=summary['dual_performance'],adaptive_video=read('adaptive-video-checks.json'),
 renderer_sha256={f:sha(R/f) for f in sorted(sources)},
 validation_scope='35 native gameplay suites; two-lane event queue tests; exact linked 3-channel decode/mix/EOF/ring/segment timing; full-height and loading/error raster; 144 projectile framebuffer scenes across both slots and stages; dual-SFX/HUD/KO framebuffer integration; frontend one-shot music, result calls, menus and bank residency; normal and dual-active combat throughput; PackRom integrity.',video_limitations=summary['limitations'])
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=memory,performance=summary['performance'],dual_performance=summary['dual_performance']),indent=2))
