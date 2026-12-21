"""Publish the initial 18-fighter build only with current-ROM validation."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda name:json.loads((O/name).read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=read('published.json');assert previous['rom_sha256']==old
checks={};reports={}
required=('package','archive','combat-feedback','projectile','adaptive-video','frontend','menus',
 'staged-loading','result-audio','expanded-performance','dual-performance','loading-raster',
 'raster-active','raster-empty','raster-idle','raster-active-pending','asm-compositor',
 'three-mixer','audio-stream','command-acquisition','final-command-acquisition',
 'final-roster-performance','final-roster-dual-performance','roster-probe')
for name in required:
 p=O/(name+'-checks.json');d=read(p.name)
 assert d['passed'] and d['rom_sha256']==new,(name,d.get('rom_sha256'),new)
 checks[p.name]=sha(p);reports[name]=d
assert len(reports['roster-probe']['cases'])==10
assert len(reports['final-command-acquisition']['cases'])==36
for name in ('final-roster-performance','final-roster-dual-performance'):
 assert {c['identity'] for c in reports[name]['cases']}==set(range(13,18))
 assert all(c['render_lines']==118 for c in reports[name]['cases'])
native=[]
for p in O.glob('*checks.json'):
 d=read(p.name);sources=d.get('sha256',{})
 if sources.get('fifo_display/game.c')==sha(R/'fifo_display/game.c'):
  assert d['passed'],p.name
  for f,h in sources.items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)>=34 and 'final-roster-native-checks.json' in native
memory=read('memory.json');assert memory['flash_bytes']<=61440 and memory['static_sram_bytes']<4096
assert reports['archive']['fighters']==18 and reports['archive']['distinct_stages']==18
limitations=[
 'Initial playable integration, not complete original move parity.',
 'Rose Soul Reflect projectile responses and Soul Illusion duplicate-hit behavior are not implemented; animation timelines are present.',
 'Adon alternate Varied Assault endings, Sakura Hadouken charge taps, repeated Rolento Patriot Circle commands and Sodom counter/recovery branches need further recovery.',
 'Captured throw geometry, timelines and release motion are implemented; conditional hit/whiff branches and universal combo parity remain incomplete.',
 'Unidentified music assignments remain provisional; new numbered fighter voices remain unassigned in the audition catalog.',
 'Representative emulator performance and stack guards do not prove every hardware or combat worst case.'
]
summary=dict(passed=True,rom_sha256=new,previous_rom_sha256=old,
 change='Initial playable Adon, Rose, Sakura, Sodom and Rolento integration; 18 selectable fighters, stages and 324 VS pairs; captured command grabs and Rolento follow-ups; FLAC-only music; SPI music directory; expanded-roster HUD fix.',
 memory=memory,flash_added=memory['flash_bytes']-previous['memory']['flash_bytes'],
 native_suites=len(native),new_grab_cases=36,pixel_scenes=900,
 performance=reports['final-roster-performance']['cases'],dual_performance=reports['final-roster-dual-performance']['cases'],
 stack_guards={n:reports[n]['stack_guard_bytes'] for n in ('frontend','menus','roster-probe','expanded-performance','dual-performance','final-roster-performance','final-roster-dual-performance','command-acquisition','final-command-acquisition')},
 limitations=limitations)
(O/'final-roster-checks.json').write_text(json.dumps(summary,indent=2))
checks['final-roster-checks.json']=sha(O/'final-roster-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
sources={p.relative_to(R).as_posix() for p in (R/'fifo_display').rglob('*') if p.suffix in ('.c','.h','.s')}
sources.update(('tools/build_fifo.py','tools/export_archive.py','tools/export_command_grabs.py',
 'tools/export_next_specials.py','tools/export_music_banks.py','tools/publish_final_roster.py',
 'assets/fighters.json','assets/projectile-art.json','assets/music-map.json','assets/music/flac-source-map.json'))
manifest=dict(rom_sha256=new,previous_rom_sha256=old,change=summary['change'],memory=memory,
 final_roster=summary,checks_sha256=checks,native_suites=len(native),
 performance=summary['performance'],dual_performance=summary['dual_performance'],
 renderer_sha256={p:sha(R/p) for p in sorted(sources)},
 validation_scope='34 native suites; 900 pixel-checked new-fighter scenes; 36 new and 62 existing AVR grab acquisitions; linked compositor/raster/audio; frontend, loading, menus, results and normal/dual-SFX performance.',
 video_limitations=limitations)
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new;temp.replace(target)
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(summary,indent=2))
