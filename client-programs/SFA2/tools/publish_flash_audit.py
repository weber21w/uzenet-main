"""Publish the flash audit only after current-ROM and source checks pass."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda n:json.loads((O/n).read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=read('published.json');assert previous['rom_sha256']==old
checks={};reports={}
for name in ('package','combat-feedback','projectile','adaptive-video','frontend','menus','staged-loading','result-audio','expanded-performance','dual-performance','loading-raster','raster-active','raster-empty','raster-idle','raster-active-pending','asm-compositor','three-mixer','audio-stream','command-acquisition'):
 p=O/(name+'-checks.json');d=read(p.name)
 assert d['passed'] and d['rom_sha256']==new,(name,d.get('rom_sha256'),new)
 checks[p.name]=sha(p);reports[name]=d
native=[]
for p in O.glob('*checks.json'):
 d=read(p.name);sources=d.get('sha256',{})
 if sources.get('fifo_display/game.c')==sha(R/'fifo_display/game.c'):
  assert d['passed'],p.name
  for f,h in sources.items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)>=36,(len(native),native) # 35 established suites + differential trace
memory=read('memory.json');baseline=json.loads((R/'build/flash-audit-baseline/memory.json').read_text())
assert memory['static_sram_bytes']==baseline['static_sram_bytes']
assert memory['flash_bytes']<baseline['flash_bytes']
# PackRom checks above verify the candidate's dependency; compare actual archive
# bytes to the previous release as well, so this remains a code-only change.
assert candidate.read_bytes()[61952:]==target.read_bytes()[61952:]
source_files=set(previous['renderer_sha256'])|{'tools/check_flash_equivalence.py','tools/test_flash_equivalence.c','tools/test_combat_feedback.c','tools/check_expanded_performance.py','tools/publish_flash_audit.py','tools/build_three_luts.py'}
summary=dict(passed=True,rom_sha256=new,previous_rom_sha256=old,
 change='Share projectile and reaction phases, pose bases and selected helpers; remove unreachable legacy impact fallback; share cycle-identical mixer decode/return and trim unreachable LUT tail.',
 flash_before=baseline['flash_bytes'],flash_after=memory['flash_bytes'],flash_saved=baseline['flash_bytes']-memory['flash_bytes'],memory=memory,
 differential=read('flash-equivalence-checks.json'),native_suites=len(native)-1,
 performance=reports['expanded-performance']['cases'],dual_performance=reports['dual-performance']['cases'],
 stack_guards={n:reports[n]['stack_guard_bytes'] for n in ('frontend','menus','expanded-performance','dual-performance','command-acquisition')},
 helper_trials={unit:len(json.loads((R/f'build/flash-helpers{suffix}/results.json').read_text())) for unit,suffix in [('game',''),('main','-main'),('audio','-audio')]},
 limits=['Representative emulator scenes and measured stack guards do not prove every hardware or combat worst case.', 'No networking code is included; remaining flash is 1700 bytes, not a verified networking budget.'])
(O/'flash-audit-checks.json').write_text(json.dumps(summary,indent=2));checks['flash-audit-checks.json']=sha(O/'flash-audit-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
manifest=dict(rom_sha256=new,previous_rom_sha256=old,change=summary['change'],memory=memory,
 flash_audit=summary,checks_sha256=checks,native_suites=summary['native_suites'],performance=summary['performance'],dual_performance=summary['dual_performance'],
 renderer_sha256={f:sha(R/f) for f in sorted(source_files)},
 validation_scope='35 native gameplay suites; 304200 baseline-equivalent packed simulation ticks across 169 pairings; exact linked mixer/stream/raster/compositor checks; frontend, loading, menus, combat feedback, projectile and result-audio emulator checks; command acquisition and normal/dual-SFX stack/performance probes; unchanged appended assets verified with PackRom.',video_limitations=summary['limits'])
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new;temp.replace(target)
(O/'published.json').write_text(json.dumps(manifest,indent=2));print(json.dumps(summary,indent=2))
