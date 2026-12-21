"""Stage immutable build 21 without rebuilding the verified ROM or artwork."""
from pathlib import Path
import hashlib,json,os,shutil,zipfile
R=Path(__file__).resolve().parents[1]
stage=R/'build/publication-20261030-build21'
assert not stage.exists(),'Release stages are immutable'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads((R/p).read_text())
summary=read('build/attract-30-summary.json');prior=read('build/attract-summary.json')
digest=sha(R/'default/BARBARIN.UZE');blob=(R/'default/BARBARIN.UZE').read_bytes()
assert summary['passed'] and summary['rom_sha256']==digest and summary['idle_ticks']==1500
assert prior['passed'] and summary['baseline_rom_sha256']==prior['rom_sha256']
before=R/'build/attract-30-before';baseline=(before/'default/BARBARIN.UZE').read_bytes()
assert hashlib.sha256(baseline).hexdigest()==prior['rom_sha256']
assert len(blob)==len(baseline) and blob[61952:]==baseline[61952:]
changed=[i for i,(a,b) in enumerate(zip(baseline[512:61952],blob[512:61952])) if a!=b]
assert changed==summary['program_changed_byte_offsets'] and len(changed)==8
assets=b''.join((R/'data'/n).read_bytes() for n in ('BARB-GFX.DAT','BARB-SPR.DAT','BARB-SND.DAT','BARB-SID.DAT'))
assert assets==blob[61952:]
manifest=read('build/attract-30-before/manifest.json')
pngs={str(p.relative_to(R)):sha(p) for base in ('resources','data') for p in (R/base).rglob('*.png')}
assert pngs==manifest['pngs'] and len(pngs)==107
server=read('build/release21-server-before.json');catalog=read('build/release21-catalog-before.json')['current']
assert server['current']['sha256']==server['stored_rom_sha256']==catalog['sha256']
assert server['current']['id']==29 and server['current']['build']==20 and server['current']['published']
assert max(x['build'] for x in server['releases'])==20
native=read(summary['native_report']);assert native['passed'] and native['rom_sha256']==digest
stage.mkdir()
(stage/'BARBARIN.UZE').write_bytes(blob)
(stage/'validation-baseline.UZE').write_bytes(baseline)
shutil.copy2(before/'Barbarian.c',stage/'validation-baseline.c')
reports={'summary.json':'build/attract-30-summary.json','native.json':summary['native_report'],
         'baseline-summary.json':'build/attract-summary.json','layout.json':'data/platform-layout.json',
         'catalog-before.json':'build/release21-catalog-before.json'}
for key,value in prior['evidence'].items():
    assert sha(R/value['path'])==value['sha256'],key
    reports['baseline-'+key+'.json']=value['path']
for name,path in reports.items():shutil.copy2(R/path,stage/name)
source='barbarian-source-build21.zip'
allowed={'.c','.h','.s','.inc','.py','.sh','.mk','.md','.json','.def','.txt','.png','.gif','.bmp',
         '.wav','.raw','.bin','.dat','.cfg','.properties','.patch','.sid','.mid','.bas'}
skip={'build','__pycache__','.git','.pytest_cache','node_modules','.codex-remote-attachments','.codex','.ssh','.aws'}
hashes={}
with zipfile.ZipFile(stage/source,'w',zipfile.ZIP_DEFLATED) as z:
    def add(p,name):
        data=p.read_bytes();z.writestr(name,data);hashes[name]=hashlib.sha256(data).hexdigest()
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
    for sub in ('client','include'):tree(Path('C:/uzenet-master/custom-firmware')/sub,'uzenet-master/custom-firmware/'+sub)
    for p in R.parents[1].glob('*'):
        if p.is_file() and ('license' in p.name.lower() or 'copying' in p.name.lower()):add(p,'uzebox-master/'+p.name)
    for p in sorted(stage.iterdir()):
        if p.suffix=='.json' or p.name.startswith('validation-baseline'):
            add(p,'uzebox-master/demos/Barbarian/release-validation/build21/'+p.name)
with zipfile.ZipFile(stage/source) as z:
    assert z.testzip() is None
    for name,h in hashes.items():assert hashlib.sha256(z.read(name)).hexdigest()==h,name
    for name,h in pngs.items():assert hashlib.sha256(z.read('uzebox-master/demos/Barbarian/'+name.replace('\\','/'))).hexdigest()==h,name
notes=(
 'Development build 21 adds a 30-second idle attract mode using the retained demonstration AI; any input on either controller returns to the title. '
 'Decapitation sets the victim health to zero immediately and clears that life gauge on the first HUD draw. '
 'Includes post-build-20 gameplay, edited artwork, ending/menu and audio fixes, the hardware SPI correction '
 '(18-clock write spacing, 17-clock write-to-read spacing), sequential RAM initialization, HSYNC corrections, clean title transitions and final assembly optimizations. '
 'B and Y are ordinary action buttons; all testing shortcuts are removed. Start opens Back/Quit; Start+Select joins/leaves UzeNet. '
 'The exact ROM passes the full 1,500-tick idle wait and twenty demonstration-exit cases, with no audio underruns or raster misses. '
 'The source archive separately includes frozen preceding-ROM gameplay, fatal-health/HUD, online and timing evidence; only eight program bytes change for this longer delay and its assets are identical. '
 'Nominal simulation is 50 Hz; a 20 ms deadline for every fresh draw remains unfinished. '
 'Flash: 61,432/61,440 bytes. Static SRAM: 3,603/4,096. SPI reservations: 130,986/131,072. '
 'Requires SD and 128 KiB SPI RAM. Save as BARBARIN.UZE in the SD root. Both online players must use the same ROM. '
 'Source: https://uzenet.us/try/'+source)
m=dict(room_rom_id='BARBNET1',build=21,title='Barbarian',version='2026-10-30 development build 21',
       bytes=len(blob),sha256=digest,source_file=source,source_sha256=sha(stage/source),
       expected_previous_build=20,expected_previous_sha256=catalog['sha256'],
       description=catalog['description'],release_notes=notes,source_files_sha256=hashes,
       proof_sha256={name:sha(stage/name) for name in reports},
       baseline_sha256=prior['rom_sha256'],baseline_source_sha256=sha(stage/'validation-baseline.c'),
       png_sha256={name.replace('\\','/'):h for name,h in pngs.items()})
(stage/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
shutil.copy2(R/'tools/publish_attract_release.py',stage/'publish_release.py')
assert sha(R/'default/BARBARIN.UZE')==digest
print(json.dumps(dict(stage=str(stage),build=21,sha256=digest,bytes=len(blob),source_bytes=(stage/source).stat().st_size,source_files=len(hashes))))
