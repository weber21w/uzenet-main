"""Publish verified resident announcers and balanced loading phases."""
import hashlib,json,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda name:json.loads((O/name).read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=read('published.json');assert previous['rom_sha256']==old
checks={}
for name in ('package','announcer','staged-loading','frontend','menus','result-audio','loading-raster','raster-active','asm-compositor','adaptive-video','expanded-performance'):
 p=O/(name+'-checks.json');d=read(p.name)
 assert d['passed'] and d['rom_sha256']==new,name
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
assert len(native)==34,len(native)
memory=read('memory.json');assert memory['flash_bytes']<=61440 and memory['static_sram_bytes']<4096
summary=dict(passed=True,rom_sha256=new,previous_rom_sha256=old if old!=new else previous['previous_rom_sha256'],
 change='Supplied announcer replacements; queued ROUND plus numeral, TIME OVER, YOU WIN, DRAW GAME and GAME OVER; result playback hold; permanent shared banks loaded before title.',
 memory=memory,native_suites=len(native),loading=read('staged-loading-checks.json'),announcer=read('announcer-checks.json'),results=read('result-audio-checks.json'),
 performance=read('expanded-performance-checks.json')['cases'],limitations=['Loading seconds are emulated console time; SD hardware may differ.','Short representative benchmarks are not a full-roster or hardware 60 FPS guarantee.','Alternate ROUND, FINAL ROUND, unused digits and the unidentified clip remain unassigned; rounds use ROUND plus 1/2/3.'])
(O/'announcer-release-checks.json').write_text(json.dumps(summary,indent=2));checks['announcer-release-checks.json']=sha(O/'announcer-release-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True)
if old!=new:
 backup=release/('SFA2-'+old[:12]+'.uze')
 if not backup.exists():shutil.copy2(target,backup)
 assert sha(backup)==old
 (release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
 temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
 temp.replace(target);assert sha(target)==new
sources=list(previous['renderer_sha256'])+['tools/export_announcer_bank.py','tools/export_audio.py','tools/build_fifo.py']
manifest=dict(rom_sha256=new,previous_rom_sha256=summary['previous_rom_sha256'],change=summary['change'],memory=memory,
 announcer_release=summary,checks_sha256=checks,native_suites=len(native),performance=summary['performance'],adaptive_video=read('adaptive-video-checks.json'),
 renderer_sha256={f:sha(R/f) for f in sources},
 validation_scope='34 unchanged native gameplay suites; production audio queue and result-event tests; emulator ROUND/numeral/FIGHT/KO plus timeout/draw/both-human-win/CPU-match-loss paths; permanent SPI bank byte comparisons and measured loads; menu controls and pixels; linked compositor; full-height raster/audio and representative combat throughput; archive prefix and PackRom integrity.',video_limitations=summary['limitations'])
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=memory,loading=summary['loading']['phases']),indent=2))
