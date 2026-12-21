"""Stage build 19's tested ROM, current source and exact-ROM validation."""
from pathlib import Path
import hashlib,json,os,shutil,zipfile
R=Path(__file__).resolve().parents[1]
stage=R/'build/publication-20261028-build19-final'
assert not (stage/'manifest.json').exists(),'Completed release stages are immutable'
summary=json.loads((R/'build/pause-summary.json').read_text())
blob=(R/'default/BARBARIA.uze').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert summary['passed'] and summary['rom_sha256']==digest
for path,expected in summary['source_sha256'].items():
    assert hashlib.sha256((R/path).read_bytes()).hexdigest()==expected,path
backgrounds=json.loads((R/'build/background-inputs-check.json').read_text())
assert backgrounds['passed'] and backgrounds['single_pixel_edits_preserved']
for row in backgrounds['inputs']:
    assert hashlib.sha256((R/row['png']).read_bytes()).hexdigest()==row['sha256'],row['png']
graphics=(R/'data/BARB-GFX.DAT').read_bytes()
assert blob[61952:61952+len(graphics)]==graphics
stage.mkdir(exist_ok=True)
(stage/'BARBARIA.UZE').write_bytes(blob)
reports={'summary.json':'build/pause-summary.json','frontend.json':'build/frontend-check.json',
    'layout.json':'data/platform-layout.json','background-inputs.json':'build/background-inputs-check.json'}
reports.update({name+'.json':path for name,path in summary['evidence'].items()})
for name,path in reports.items():shutil.copyfile(R/path,stage/name)
source='barbarian-source-build19.zip'
allowed={'.c','.h','.s','.inc','.py','.sh','.mk','.md','.json','.def','.txt','.png','.gif','.bmp',
    '.wav','.raw','.bin','.dat','.cfg','.properties','.patch','.sid','.mid'}
skip={'build','__pycache__','.git','.pytest_cache','node_modules'}
with zipfile.ZipFile(stage/source,'w',zipfile.ZIP_DEFLATED) as z:
    def add_tree(base,prefix,project=False):
        for directory,dirs,files in os.walk(base):
            dirs[:]=sorted(d for d in dirs if d not in skip)
            for name in sorted(files):
                p=Path(directory)/name;rel=p.relative_to(base)
                if project and rel.parts[0]=='default' and rel.as_posix()!='default/Makefile':continue
                if p.suffix.lower() not in allowed and p.name not in {'Makefile','COPYING','LICENSE','LICENSE.txt'}:continue
                if any(x in p.name.lower() for x in ('secret','credential','private-key')):continue
                z.write(p,(Path(prefix)/rel).as_posix())
    add_tree(R,'uzebox-master/demos/Barbarian',True)
    add_tree(R.parents[1]/'kernel','uzebox-master/kernel')
    for sub in ('client','include'):
        add_tree(Path('C:/uzenet-master/custom-firmware')/sub,'uzenet-master/custom-firmware/'+sub)
    for p in R.parents[1].glob('*'):
        if p.is_file() and ('license' in p.name.lower() or 'copying' in p.name.lower()):z.write(p,'uzebox-master/'+p.name)
    for p in sorted(stage.glob('*.json')):
        z.write(p,'uzebox-master/demos/Barbarian/release-validation/build19/'+p.name)
with zipfile.ZipFile(stage/source) as z:
    for path,expected in summary['source_sha256'].items():
        assert hashlib.sha256(z.read('uzebox-master/demos/Barbarian/'+path)).hexdigest()==expected,path
    assert z.testzip() is None
manifest=dict(room_rom_id='BARBNET1',build=19,title='Barbarian',version='2026-10-28 development build 19',
    bytes=len(blob),sha256=digest,source_file=source,
    source_sha256=hashlib.sha256((stage/source).read_bytes()).hexdigest(),
    asset_bytes={label:(R/'data'/name).stat().st_size for label,name in
        [('graphics','BARB-GFX.DAT'),('sprites','BARB-SPR.DAT'),('sound','BARB-SND.DAT')]},
    description='Development Barbarian port for Uzebox: SFA2 SPI video, scrolling stages, C64 music, 24 ADPCM2 effects and two-player UzeNet. Requires SD card and 128 KiB SPI RAM. Save as BARBARIA.UZE in the SD card root.',
    release_notes=(
        'Development build 19: Start opens an in-game BACK/QUIT menu. Up/Down selects; B or Start confirms; Y returns to play. Back restores the exact frozen battle, preserving the camera, background and permanent blood. Confirmation buttons must be released before combat resumes. Either controller can pause local versus; the opener controls the menu. UzeNet synchronizes pause, selection, Back and Quit on both consoles, using canonical input, checksums and rollback. Music continues during pause and UART cancellation. '
        'The title now enlarges the original Amiga banner and stone figures, removes the unused high-score table, and preserves the complete menu header. Editable PNGs remain build inputs. The game-local kernel reads eight controller bits: B is the original fire button and menu confirmation; Y is menu back and the offline controller-1 instant-decapitation test shortcut. A, X and shoulders are unused. Start+Select joins/leaves UzeNet. '
        'Retains foreground blood occlusion, three-row steel/red life bars, resident poses, full 214x128 scrolling stages and snakes, steel and bloody blades, muscle definition, blood pools/trails, the flying head, gnome and endings. Original combat rules and the existing packed gameplay/audio assets are unchanged from the preceding local title build. Steady 50 fresh images per second remains unfinished. '
        'Uses 61,354 flash bytes, 3,621 static SRAM bytes and 130,928 of 131,072 SPI bytes, leaving 144 SPI bytes free. The music control ring remains 1 KiB; menu font/text uses 487 resident SPI bytes. The native stack watermark leaves 169 bytes untouched. '
        'The exact ROM passes 113 gameplay/render fixtures, both original endings and menu restarts, all 24 complete effect waveforms, 13,312 linked pause cases, 1,024 CRC cases, 512 snapshot transfers and 864 mixer cases. Two consoles pass five settled checks over 320 updates plus synchronized Back/Quit, with zero music underruns. Physical hardware and a full natural match playthrough remain unverified; intermittent connection-ticket timeouts are not claimed resolved. Both players must use this ROM. Source: https://uzenet.us/try/'+source))
(stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8',newline='\n')
shutil.copyfile(R/'tools/publish_pause_release.py',stage/'publish_release.py')
print(json.dumps(dict(stage=str(stage),bytes=len(blob),sha256=digest,source_bytes=(stage/source).stat().st_size)))
