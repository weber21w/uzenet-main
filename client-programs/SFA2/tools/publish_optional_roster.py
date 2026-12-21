"""Publish only the tested default profile; retain explicit unfinished scope."""
import hashlib,json,shutil,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
candidate=O/'SFA2.uze';target=R/'default/SFA2.uze';digest=sha(candidate)
assert not read(O/'build-profile.json')['full_roster']
checks={}
for name in ('package','archive','optional-roster','combat-feedback','projectile','adaptive-video','frontend','menus','staged-loading','result-audio','expanded-performance','dual-performance','super-input-rules','palette','alpha-counter-avr','air-normal-avr','banner-scroll','intro','fixed-assembly','loader','title-media'):
 p=O/(name+'-checks.json');d=read(p)
 assert d['passed'] and d['rom_sha256']==digest,name
 checks[p.name]=sha(p)
native=[]
for p in O.glob('*checks.json'):
 d=read(p)
 if not isinstance(d,dict):continue
 sources=d.get('sha256',{})
 if sources.get('fifo_display/game.c')==sha(R/'fifo_display/game.c'):
  assert d['passed'],p
  for f,h in sources.items():assert sha(R/f)==h,(p,f)
  native.append(p.name);checks[p.name]=sha(p)
assert len(native)>=38,len(native)
# The final full-roster-only fix must compile away in the default build.
avr=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-objcopy.exe')
binary=R/'build/roster-size-0/SFA2.bin'
subprocess.run([str(avr),'-O','binary','-R','.eeprom',str(binary.with_suffix('.elf')),str(binary)],check=True)
assert binary.read_bytes()==(O/'SFA2-walk.bin').read_bytes()
previous=read(O/'published.json');old=sha(target);assert previous['rom_sha256']==old
release=R/'build/releases';release.mkdir(exist_ok=True)
backup=release/('SFA2-'+old[:12]+'.uze')
if not backup.exists():shutil.copy2(target,backup)
assert sha(backup)==old
(release/('SFA2-'+old[:12]+'.json')).write_text(json.dumps(previous,indent=2))
manifest=dict(rom_sha256=digest,previous_rom_sha256=old,
 change='Connected human jumping punches and kicks for all sequence fighters to the recovered air-normal pose and collision timelines. Attack timing runs independently from the original neutral/forward/back jump trajectory, with landing poses taking precedence. Tested all six buttons, both players and early/mid/late inputs. Gameplay-only GCC forward-propagation adjustment recovers flash without changing renderer or mixer settings; flash 60390 bytes, static SRAM 3732 bytes. Default continues to omit Rose, Sodom and Rolento; animated-background repaint remains a separate experiment.',
 memory=read(O/'memory.json'),profile=read(O/'build-profile.json'),native_suites=len(native),checks_sha256=checks,
 validation_scope='Both native roster profiles, source-derived continuations at all strengths/facings, all general native suites including 1728 air-normal cases and airborne collision tests, existing/final special suites, physical-pad AVR air-normal checks, and default-profile emulator frontend, menus, loading, results, projectiles, video and normal/dual-SFX performance.',
 limitations=['The intro is a 57-second reduced-palette 15fps, 160x118 conversion with montage timing stretched to the Saturn opening track. Movie-priority fallback consumes 153600 disk bytes/second before FAT and command overhead. Buffer-pressure tests inject scheduler consumption, not physical SD latency; real-card tolerance is unmeasured. Early skip or low-buffer fallback increases the subsequent character-select load. Individual character ending scripts and alternate victory poses are not imported.',
 'The Z transition uses three original artwork keyframes over 48 ticks, simplifying the continuous SNES wipe. Alpha Counters use press-edge inputs and the existing 17-tick recovery-motion window; per-attempt original randomized input timing and CPU counter decisions are not imported. Original level-two/three super chords remain simultaneous.',
 'Remaining-move pass is incomplete: Rose Reflect/Illusion and Sodom special ground-recovery branches remain. Sodom failed-counter damage scaling is not imported; descent is checked against scaled port timelines.',
 f"Optional all-18-fighter code measures {read(O/'roster-size-checks.json')[1]['flash']} bytes, exceeding the 61440-byte application limit. Optional paths were tested natively; no full-roster AVR release is published.",
 'Omitted fighter assets and stable archive IDs are retained; the archive is not pruned.',
 'Representative emulator checks do not establish all-scene hardware performance or stack safety.'],
 build_tools_sha256={name:sha(R/name) for name in ('tools/build_fifo.py','tools/relink_fifo.py','tools/measure_roster_profiles.py','tools/test_air_normals.c','tools/check_air_normals_avr.py')},
 sources_sha256={str(p.relative_to(R)):sha(p) for p in (R/'fifo_display').glob('*') if p.suffix in ('.c','.h','.s')})
temp=target.with_suffix('.tmp.uze');shutil.copy2(candidate,temp);assert sha(temp)==digest;temp.replace(target)
(O/'published.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(dict(rom_sha256=digest,memory=manifest['memory'],native_suites=len(native)),indent=2))
