from pathlib import Path
import hashlib,json,shutil
R=Path('.');O=R/'build/audio-fifo';rom=O/'SFA2.uze';digest=hashlib.sha256(rom.read_bytes()).hexdigest();checks={}
# A portrait-only correction may reuse combat/loader results only when every
# byte outside Gen's seventeen disk-only versus pages is identical.
equivalent=None
fix_path=O/'frontend-portrait-fix.json'
if fix_path.exists():
 fix=json.loads(fix_path.read_text())
 if fix['rom_sha256']==digest:
  old=(R/fix['previous_package']).read_bytes();new=rom.read_bytes();meta=json.loads((O/'assets.json').read_text())
  assert hashlib.sha256(old).hexdigest()==fix['previous_rom_sha256'] and len(old)==len(new)
  cursor=0
  for pair,offset in enumerate(meta['archive_versus']):
   if pair//9!=5 and pair%9!=5:continue
   start=61952+offset;assert old[cursor:start]==new[cursor:start];cursor=start+25600
  assert old[cursor:]==new[cursor:]
  equivalent=fix['previous_rom_sha256'];checks['frontend-portrait-fix']=hashlib.sha256(fix_path.read_bytes()).hexdigest()
for n in ('interaction-rendering-checks','projectile-checks','staged-loading-checks','recovery-roll-checks','announcer-checks','loader-checks','loading-raster-checks','frontend-checks','selection-checks','roster-gameplay-checks','expanded-performance-checks','fighter-color-checks','archive-checks'):
 p=O/(n+'.json');d=json.loads(p.read_text());assert d['passed'] and (d['rom_sha256']==digest or (d['rom_sha256']==equivalent and n in ('recovery-roll-checks','announcer-checks','loader-checks','loading-raster-checks','selection-checks','roster-gameplay-checks','expanded-performance-checks'))),n;checks[n]=hashlib.sha256(p.read_bytes()).hexdigest()
for n in ('package-checks',):
 p=O/(n+'.json');d=json.loads(p.read_text());assert d['passed'] and d['rom_sha256']==digest;checks[n]=hashlib.sha256(p.read_bytes()).hexdigest()
native=[]
for p in O.glob('*checks.json'):
 d=json.loads(p.read_text())
 if 'sha256' in d and 'fifo_display/game.c' in d['sha256']:
  assert d['passed']
  for f,h in d['sha256'].items():assert hashlib.sha256((R/f).read_bytes()).hexdigest()==h,(p,f)
  native.append(p.name);checks[p.stem]=hashlib.sha256(p.read_bytes()).hexdigest()
assert len(native)==29
release=R/'build/releases';release.mkdir(exist_ok=True);target=R/'default/SFA2.uze'
if target.exists():
 old=hashlib.sha256(target.read_bytes()).hexdigest();backup=release/('SFA2-'+old[:12]+'.uze')
 if not backup.exists():shutil.copy2(target,backup)
temp=target.with_suffix('.tmp.uze');shutil.copy2(rom,temp);assert hashlib.sha256(temp.read_bytes()).hexdigest()==digest
try:temp.replace(target)
except PermissionError:
 # Some emulator file handles permit writes but deny Windows rename/delete.
 # The previous package is backed up above; verify the complete replacement.
 shutil.copyfile(temp,target)
 assert hashlib.sha256(target.read_bytes()).hexdigest()==digest
 temp.unlink()
assert hashlib.sha256(target.read_bytes()).hexdigest()==digest
combat=json.loads((O/'roster-gameplay-checks.json').read_text())
menu=json.loads((O/'selection-checks.json').read_text())
manifest=dict(rom_sha256=digest,regression_equivalent_rom_sha256=equivalent,published='default/SFA2.uze',fighters=[f['name'] for f in json.loads((R/'assets/fighters.json').read_text())],memory=json.loads((O/'memory.json').read_text()),native_suites=len(native),matchup_cases=len(combat['cases']),combat_scenes=sum(c['scenes'] for c in combat['cases']),menu_scenes=menu['menu_scenes'],checks_sha256=checks,music_mapping='provisional: assets/music-map.json',limitations=['Birdie, Akuma and Zangief have normals, normal throws and reactions; specials, supers and command grabs remain unimplemented','Birdie voice clips are not supplied','One captured standing throw variant per fighter; strength variants and exact throw-box eligibility are not recovered','Throw range, protection and damage pipeline are simplified; victim offsets were captured against Ryu','Akuma and Zangief versus pages use original selection portraits as a fallback','Dan projectile has only one distinct recovered image; two-image loop duplicates it','Projectile clash durability is simplified; both shots are removed','Manual recovery-roll buffering, duration by strength and attack eligibility are provisional','Gen stance switching and move-specific follow-ups remain incomplete','Static reduced-palette stages','Round lettering uses original art without the horizontal distortion animation; later-round timing shares the captured round-two schedule','Selection music restarts after SD bank loads','Character-specific cancels and exact projectile range behavior remain incomplete'])
(O/'published.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(dict(published=str(target.resolve()),sha256=digest,bytes=target.stat().st_size,native_suites=len(native))))
