"""Stage immutable build 20 with source and exact-ROM graphics validation."""
from pathlib import Path
import hashlib,json,os,shutil,zipfile
R=Path(__file__).resolve().parents[1]
stage=R/'build/publication-20261029-build20'
assert not (stage/'manifest.json').exists(),'Completed release stages are immutable'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
summary=json.loads((R/'build/asm-graphics-summary.json').read_text())
digest=sha(R/'default/BARBARIN.UZE')
assert summary['passed'] and summary['adopted'] and summary['rom_sha256']==digest
for p,h in summary['source_sha256'].items():assert sha(R/p)==h,p
catalog=json.loads((R/'build/release20-catalog-before.json').read_text())
assert catalog['current']['id']==29 and catalog['current']['build']==19 and catalog['current']['published']
assert max(v['build'] for v in catalog['releases'])==19
backgrounds=json.loads((R/'build/background-inputs-check.json').read_text())
assert backgrounds['passed'] and backgrounds['single_pixel_edits_preserved']
for row in backgrounds['inputs']:assert sha(R/row['png'])==row['sha256'],row['png']
blob=(R/'default/BARBARIN.UZE').read_bytes()
assets=b''.join((R/'data'/n).read_bytes() for n in ('BARB-GFX.DAT','BARB-SPR.DAT','BARB-SND.DAT','BARB-SID.DAT'))
assert blob[61952:]==assets
public=(R/'build/publication-20261028-build19-final/BARBARIA.UZE').read_bytes()
assert public[61952:]==assets,'Packed assets changed since public build 19'
with zipfile.ZipFile(R/'build/publication-20261028-build19-final/barbarian-source-build19.zip') as previous:
 assert previous.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
stage.mkdir(exist_ok=True)
(stage/'BARBARIN.UZE').write_bytes(blob)
reports={'summary.json':'build/asm-graphics-summary.json','layout.json':'data/platform-layout.json',
 'background-inputs.json':'build/background-inputs-check.json','catalog-before.json':'build/release20-catalog-before.json',
 'rom-target.json':'build/barbarin-target-check.json'}
reports.update({k+'.json':v for k,v in summary['proofs'].items()})
for name,p in reports.items():shutil.copyfile(R/p,stage/name)
source='barbarian-source-build20.zip'
allowed={'.c','.h','.s','.inc','.py','.sh','.mk','.md','.json','.def','.txt','.png','.gif','.bmp',
 '.wav','.raw','.bin','.dat','.cfg','.properties','.patch','.sid','.mid'}
skip={'build','__pycache__','.git','.pytest_cache','node_modules'}
source_hashes={}
with zipfile.ZipFile(stage/source,'w',zipfile.ZIP_DEFLATED) as z:
 def add(p,name):
  z.write(p,name);source_hashes[name]=sha(p)
 def tree(base,prefix,project=False):
  for directory,dirs,files in os.walk(base):
   dirs[:]=sorted(d for d in dirs if d not in skip)
   for name in sorted(files):
    p=Path(directory)/name;rel=p.relative_to(base)
    if project and rel.parts[0]=='default' and rel.as_posix()!='default/Makefile':continue
    if p.suffix.lower() not in allowed and p.name not in {'Makefile','COPYING','LICENSE','LICENSE.txt'}:continue
    if any(v in p.name.lower() for v in ('secret','credential','private-key')):continue
    add(p,(Path(prefix)/rel).as_posix())
 tree(R,'uzebox-master/demos/Barbarian',True)
 tree(R.parents[1]/'kernel','uzebox-master/kernel')
 for sub in ('client','include'):
  tree(Path('C:/uzenet-master/custom-firmware')/sub,'uzenet-master/custom-firmware/'+sub)
 for p in R.parents[1].glob('*'):
  if p.is_file() and ('license' in p.name.lower() or 'copying' in p.name.lower()):add(p,'uzebox-master/'+p.name)
 for p in sorted(stage.glob('*.json')):add(p,'uzebox-master/demos/Barbarian/release-validation/build20/'+p.name)
 # Retain the documented, frozen ancestry for the cumulative optimizations.
 for family in ('asm-presentation','asm-frame','asm-sid-refill','sd-window','asm-palette'):
  p=R/'build'/(family+'-summary.json')
  add(p,'uzebox-master/demos/Barbarian/release-validation/build20/ancestry/'+p.name)
with zipfile.ZipFile(stage/source) as z:
 assert z.testzip() is None
 for p,h in source_hashes.items():assert hashlib.sha256(z.read(p)).hexdigest()==h,p
notes=(
 'Development build 20 changes the ROM target and runtime asset filename to BARBARIN.UZE and collects AVR assembly and scheduling optimizations since build 19: '
 'packed-pixel composition, row/history preparation, frame dispatch, coordinate projection and smoothing, '
 'SID synthesis/refill, SD admission and dedicated graphics SPI transfers. Graphics writes use 17 clocks '
 'per byte; reads retain their read-before-write ordering and 18-clock cadence. Original gameplay and '
 'all packed graphics, sound and music assets remain unchanged. Retains scrolling, foreground occlusion, '
 'steel/bloody swords, varied blood, flying head, goblin cleanup, title and Back/Quit menus, boss and both endings. '
 'Simulation remains nominally 50 Hz; consistent 50 fresh draws per second is unfinished. '
 'Flash: 61,372/61,440 bytes. Static SRAM: 3,601/4,096. SPI reservations: 130,928/131,072, leaving 144 bytes. '
 'The exact ROM passes 113 native gameplay/render fixtures, all 24 complete effect waveforms through both lanes, '
 '1,800 linked graphics transfers including 780 interrupt cases, 56 scanout cases, native Back/Quit preservation '
 'and five settled two-console rollback checks with synchronized menus. Music plus two active effects passes '
 'render stress without underruns. Physical hardware/card timing, full natural campaign playtesting and '
 'Internet loss/jitter remain unverified; intermittent connection-ticket timeouts are not claimed resolved. '
 'B is fire/confirm; Y is back and the offline instant-decapitation shortcut; Start opens Back/Quit; '
 'Start+Select joins/leaves UzeNet. Both players must use this ROM. Requires SD card and 128 KiB SPI RAM. '
 'Save as BARBARIN.UZE in the SD root. Source: https://uzenet.us/try/'+source)
m=dict(room_rom_id='BARBNET1',build=20,title='Barbarian',version='2026-10-29 development build 20',
 bytes=len(blob),sha256=digest,source_file=source,source_sha256=sha(stage/source),
 expected_previous_build=19,expected_previous_sha256=catalog['current']['sha256'],
 description=catalog['current']['description'].replace('BARBARIA.UZE','BARBARIN.UZE'),release_notes=notes,
 source_files_sha256=source_hashes,proof_sha256={name:sha(stage/name) for name in reports},
 assets_unchanged_since_build19=True)
(stage/'manifest.json').write_text(json.dumps(m,indent=2)+'\n',encoding='utf-8',newline='\n')
shutil.copyfile(R/'tools/publish_assembly_release.py',stage/'publish_release.py')
print(json.dumps(dict(stage=str(stage),sha256=digest,bytes=len(blob),source_bytes=(stage/source).stat().st_size)))
