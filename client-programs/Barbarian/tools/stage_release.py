"""Prepare the tested development release and its corresponding source archive."""
from pathlib import Path
import hashlib,json,shutil,zipfile,os

root=Path(__file__).resolve().parents[1]
png_proof=json.loads((root/'build/background-inputs-check.json').read_text())
assert png_proof['passed']
for row in png_proof['inputs']:
    assert hashlib.sha256((root/row['png']).read_bytes()).hexdigest()==row['sha256'],'PNG changed since validation'
graphics=(root/'data/BARB-GFX.DAT').read_bytes()
assert (root/'default/BARBARIA.uze').read_bytes()[61952:61952+len(graphics)]==graphics,'Rebuild the ROM after background edits'
stage=root/'build/publication-20261028-build18'
assert not (stage/'manifest.json').exists(),'Completed release stages are immutable'
stage.mkdir(exist_ok=True)
shutil.copyfile(root/'default/BARBARIA.uze',stage/'BARBARIA.UZE')
digest=hashlib.sha256((root/'default/BARBARIA.uze').read_bytes()).hexdigest()
rendering=json.loads((root/'build/blood-foreground-render-summary.json').read_text())
assert digest==rendering['rom_sha256']
for path,expected in rendering['source_sha256'].items():
    assert hashlib.sha256((root/path).read_bytes()).hexdigest()==expected,path
reports=[p for p in sorted((root/'build/network-room').glob('*/results.json'))
         if (r:=json.loads(p.read_text())).get('passed') and r.get('rom_sha256')==digest]
assert reports,'No passing network report for this ROM'
network_report=reports[-1].relative_to(root).as_posix()
for src,name in [('build/blood-fg-native/results.json','startup.json'),
                 ('build/blood-fg-native/results.json','motion.json'),
                 ('build/sfx-filter-check.json','sfx-filters.json'),
                 ('data/sfx-filter-search.json','sfx-selection.json'),
                 ('build/sfx-mastering-check.json','sfx-mastering.json'),
                 ('data/sfx-mastered/manifest.json','mastering-targets.json'),
                 ('build/blood-fg-audio/results.json','playback.json'),
                 ('build/frontend-check.json','frontend.json'),
                 ('build/blood-fg-native/results.json','scrolling.json'),
                 ('build/release18-camera/results.json','camera.json'),
                 ('build/blood-foreground-render-summary.json','rendering.json'),
                 ('build/blood-fg-evidence/compositor.json','instructions.json'),
                 ('build/blood-fg-evidence/producer.json','producer.json'),
                 ('build/blood-fg-evidence/hud.json','hud.json'),
                 ('build/blood-fg-evidence/blood_asm.json','blood-foreground-asm.json'),
                 ('build/throne-woman-lowered/changes.json','woman-position.json'),
                 (network_report,'network.json'),
                 ('build/amiga-graphics-check.json','graphics.json'),
                 ('build/blit-pairs-check.json','blitter.json'),
                 ('data/platform-layout.json','layout.json'),
                 ('build/network-validation-summary.json','network-summary.json'),
                 ('build/sid/stream-check.json','sid-stream.json'),
                 ('build/audio-check/mix-headroom.json','headroom.json'),
                 ('build/scaling-check/results.json','scaling.json'),
                 ('build/fighter-details/check.json','fighter-details.json'),
                 ('data/foreground.json','foreground.json'),
                 ('build/controls-check.json','controls.json'),
                 ('build/walking-comparison.json','walking.json'),
                 ('build/walk-motion-check.json','walk-unit.json'),
                 ('build/startup-defaults-check.json','defaults.json'),
                 ('build/audio-check/three-mixer-checks.json','mixer.json'),
                 ('build/ending-logic-check.json','ending-logic.json'),
                 ('build/ending-assets-check.json','ending-assets.json')]:
    shutil.copyfile(root/src,stage/name)

for src,name in [('build/blood-check.json','blood.json'),
                 ('build/blades-check.json','blades.json'),
                 ('build/head-football-check.json','head-football.json'),
                 ('build/head-flight-check.json','head-flight.json'),
                 ('build/background-inputs-check.json','background-inputs.json'),
                 ('build/enemy-colors-check.json','enemy-colors.json')]:
    shutil.copyfile(root/src,stage/name)

source='barbarian-source-build18.zip'
allowed={'.c','.h','.s','.S','.inc','.py','.sh','.mk','.md','.json','.def',
         '.txt','.png','.gif','.bmp','.wav','.raw','.bin','.dat','.cfg','.properties','.patch','.sid','.mid'}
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
                z.write(p,str(Path(prefix)/rel))
    add_tree(root,'uzebox-master/demos/Barbarian',True)
    add_tree(root.parents[1]/'kernel','uzebox-master/kernel')
    for sub in ('client','include'):
        add_tree(Path('C:/uzenet-master/custom-firmware')/sub,'uzenet-master/custom-firmware/'+sub)
    for p in (root.parents[1]).glob('*'):
        if p.is_file() and ('license' in p.name.lower() or 'copying' in p.name.lower()):z.write(p,'uzebox-master/'+p.name)
    for p in sorted(stage.glob('*.json')):
        z.write(p,'uzebox-master/demos/Barbarian/release-validation/build18/'+p.name)

blob=(stage/'BARBARIA.UZE').read_bytes()
validated_stack_margin=json.loads((stage/'startup.json').read_text())['stack_watermark']['untouched_margin']
layout=json.loads((stage/'layout.json').read_text())
m=dict(room_rom_id='BARBNET1',build=18,title='Barbarian',
       version='2026-10-28 development build 18',bytes=len(blob),
       sha256=hashlib.sha256(blob).hexdigest(),source_file=source,
       source_sha256=hashlib.sha256((stage/source).read_bytes()).hexdigest(),
       asset_bytes={label:(root/'data'/name).stat().st_size for label,name in
                    [('graphics','BARB-GFX.DAT'),('sprites','BARB-SPR.DAT'),('sound','BARB-SND.DAT')]},
       description='Development Barbarian port for Uzebox: 160x128 SFA2 SPI video, scrolling stages, C64 music, 24 ADPCM2 effects and two-player UzeNet. Requires SD card and 128 KiB SPI RAM. Save as BARBARIA.UZE in the SD card root.',
       release_notes=(
           'Development build 18: blood passes behind the original foreground columns, including airborne droplets and permanent deposits. Uses the shared sprite contour decoder: no foreground redraw or new buffers, no extra contour reads for interior blood, one packed byte per affected edge row. Odd boundaries can hide one extra blood pixel due to byte alignment. '
           'Includes the three-row steel HUD with blood-red gauges. P1 drains left and P2 right; changed health updates use P1/rest/P2/rest slots and synchronize both buffers. Two background rows become visible. Death repair skips unused rows while retaining high actors and heads. '
           'The compressed effect FIFO producer is now AVR assembly with exact wrap, repeat, EOF and head publication behavior. Existing producer state uses a checked contiguous layout for smaller relative-address loads. All 24 complete effect DAC waveforms match through both playback lanes. Music/effect gains remain 32/88/88 with saturation, never wraparound. '
           'Retains resident poses, full scaled 214x128 scrolling backgrounds and snakes, editable PNG inputs, original gameplay, steel swords and muscle definition, blood variation, head pools, neck drag trails, gnome and endings. Canonical gameplay, packed assets and SID synthesis are unchanged from build 17. '
           'Matched composition means: moving 20.503 ms, wounds 18.337 ms, camera offsets 20.389 ms, controlled pose changes 27.722 ms; interrupts and raster/SPI waits included, cached swaps excluded. Foreground blood clipping leaves ordinary draw means effectively unchanged. Simulation remains approximately 50 Hz; steady 50 distinct images per second is unfinished. '
           f'SPI RAM reservations: {layout["reserved"]}/131072 bytes, {layout["free"]} free. The music control ring is 1 KiB. Flash uses 61,414 bytes and static SRAM 3,618 bytes. Native stack margin: {validated_stack_margin} bytes. '
           'Validation includes 113 native gameplay/endings cases, all stage pixel oracles, menus, all 24 DAC effects, five settled two-console checks, 11,880 host blood/foreground cases, 1,320 linked AVR blood cases, 1,792 contour cases, 114,920 HUD cases and 10,624 audio producer cases. Physical hardware and a full natural match playthrough remain pending; intermittent connection-ticket timeouts are not claimed resolved. '
           'START+SELECT joins/leaves UzeNet; offline controller-1 SL instantly decapitates the opponent for testing. Requires SD card and 128 KiB SPI RAM; save as BARBARIA.UZE in the SD root. Source: https://uzenet.us/try/'+source))
(stage/'manifest.json').write_text(json.dumps(m,indent=2)+'\n')
shutil.copyfile(root/'tools/publish_release.py',stage/'publish_release.py')
print(json.dumps(dict(stage=str(stage),bytes=len(blob),sha256=m['sha256'],source_bytes=(stage/source).stat().st_size)))
