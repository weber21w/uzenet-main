"""Publish the verified repeat-front fix and cropped selection window."""
import hashlib,json,os,shutil
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda name:json.loads((O/name).read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';new=sha(candidate);old=sha(target)
previous=read('published.json');assert previous['rom_sha256']==old
baseline=read('present-boundary-baseline-checks.json')
assert baseline['passed'] and baseline['busy_at_video']==1
assert baseline['rom_sha256'] in (old,previous.get('previous_rom_sha256'))
names=('adaptive-video','frontend','roster-probe','loading-raster','expanded-performance','package',
 'announcement-performance','raster-active','raster-active-short','projectile','asm-compositor','mixer-budget',
 'deadline-publication','present-boundary','publication-budget','select-crop')
checks={}
for name in names:
 p=O/(name+'-checks.json');d=read(p.name)
 assert d['passed'] and d['rom_sha256']==new,name
 checks[p.name]=sha(p)
traces={}
for i in (0,12):
 name=f'scene-deadlines-{i}-publication.json';d=read(name)
 assert d['passed'] and d['rom_sha256']==new
 checks[name]=sha(O/name)
 traces[i]={k:d[k] for k in ('fields','completed_scenes','repeated_rasters','max_consecutive_repeats','scene_ms')}
native=[]
for p in O.glob('*checks.json'):
 d=read(p.name)
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed'],p.name
  for f,h in d['sha256'].items():assert sha(R/f)==h,(p.name,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)==33,len(native)
memory=read('memory.json')
assert memory['flash_bytes']<=61440 and memory['static_sram_bytes']<4096
summary=dict(passed=True,rom_sha256=new,previous_rom_sha256=baseline['rom_sha256'],
 change='Wait before changing shared scanout descriptors; repeat the old front on late publication. Render select source rows 17..126 at their existing physical position; retain all 118 combat lines.',
 publication_before=baseline,publication_after=read('present-boundary-checks.json'),
 publication_budget=read('publication-budget-checks.json'),selection=read('select-crop-checks.json'),
 memory=memory,flash_added=memory['flash_bytes']-61068,performance=read('expanded-performance-checks.json')['cases'],traces=traces,
 limitations=['The black-video path was deliberately reproduced at the publication boundary; this does not establish its frequency on hardware or exclude other causes.',
 'Throughput and trace protocols are separate short emulator runs, not a full-roster 60 FPS guarantee.',
 'SPI source reads and framebuffer writes share one bus. Existing sprite-read blending remains; no extra buffer or partial-sprite publication was added.'])
(O/'publication-window-checks.json').write_text(json.dumps(summary,indent=2))
checks['publication-window-checks.json']=sha(O/'publication-window-checks.json')
checks['present-boundary-baseline-checks.json']=sha(O/'present-boundary-baseline-checks.json')
release=R/'build/releases';release.mkdir(exist_ok=True)
if old!=new:
 backup=release/('SFA2-'+old[:12]+'.uze')
 # A backup link survives the atomic replacement below without duplicating
 # the 22 MB archive on this nearly full volume. Never overwrite it in place.
 if not backup.exists():os.link(target,backup)
 assert sha(backup)==old
 (release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
 temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==new
 temp.replace(target);assert sha(target)==new
manifest=dict(previous)
for key in ('row_batch','frame_budget'):manifest.pop(key,None)
manifest.update(rom_sha256=new,previous_rom_sha256=baseline['rom_sha256'],change=summary['change'],
 publication_window=summary,memory=memory,checks_sha256=checks,native_suites=len(native),performance=summary['performance'],
 adaptive_video=read('adaptive-video-checks.json'),
 renderer_sha256={f:sha(R/f) for f in ('fifo_display/main.c','fifo_display/compositor.s','fifo_display/audio.c','fifo_display/bus.c','fifo_display/mixer/stock.s','fifo_display/scanout.s','fifo_display/videoMode.def.h','fifo_display/frame_budget.h','fifo_display/game.c','fifo_display/game.h')},
 validation_scope='Forced late-publication repeat of all 118 old-front rows; 242 linked publication/camera cases; 24,576 SPI guard and 2,049 row-batch cases; 1,200 span and 5,000 row cases; all 602 idle frames and 13 select windows; 360 live combat/HUD scenes; projectiles, frontend, loading, raster, audio and announcement checks; 480 traced fields; 33 native suites retain current dependency hashes; PackRom package verified.',
 video_limitations=summary['limitations'],
 announcement_performance={k:v for k,v in read('announcement-performance-checks.json').items() if k!='samples'})
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(published=str(target),rom_sha256=new,memory=memory,performance=summary['performance'],traces=traces),indent=2))
