"""Build the native six-mission campaign as one padded UZE with embedded assets."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import zlib
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/port'
UZEBOX=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))
KERNEL=UZEBOX/'kernel'
def run(command,**kwargs):
    p=subprocess.run(list(map(str,command)),text=True,capture_output=True,**kwargs)
    if p.returncode:raise RuntimeError(p.stdout+p.stderr)
    if p.stderr:print(p.stderr,end='')
    return p.stdout
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--assets',action='store_true')
    ap.add_argument('--graphics',type=Path,help='Import an editable graphics.png + manifest.json directory')
    ap.add_argument('--output',type=Path,help='Write a preview UZE here instead of replacing default/OPWOLF.UZE')
    args=ap.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    release=json.loads((ROOT/'official-rom.json').read_text())
    assert len(release['room_rom_id'])==8 and 0<release['build']<=0xffffffff
    (OUT/'rom_identity.inc').write_text('#define OW_ROM_ID '+json.dumps(release['room_rom_id'])+'\n#define OW_ROM_BUILD '+str(release['build'])+'\n')
    stamp=OUT/'assets.json';source=ROOT/'assets/Operation Wolf (U) [!].sms'
    import extract_assets
    generator=hashlib.sha256(b''.join((ROOT/'tools'/p).read_bytes() for p in ('extract_assets.py','sms_reference.py','build_game.py','build_title.py','build_hud.py','source_game.py'))).hexdigest()
    record=json.loads(stamp.read_text()) if stamp.exists() else {}
    missing=any(not (OUT/name).exists() for name in ('assets.h','BASE.DAT','game_initial.h','game_sprites.h','game_stages.h'))
    if args.assets or missing or record.get('generator')!=generator or record.get('rom',{}).get('sha256')!=hashlib.sha256(source.read_bytes()).hexdigest():
        record=extract_assets.extract()
        import build_game
        record['game']=build_game.extract();record['generator']=generator
        shutil.copy2(OUT/'WOLF.DAT',OUT/'BASE.DAT')
        stamp.write_text(json.dumps(record,indent=2)+'\n')
    import lift_game
    lift_game.generate()
    import lift_avr
    lift_avr.generate()
    import build_hud
    build_hud.generate()
    import build_audio
    audio=build_audio.generate()
    base=record['game']['payload_bytes']
    scenes=(ROOT/'assets/presentation/scenes.bin').read_bytes()
    base_data=(OUT/'BASE.DAT').read_bytes()
    assert len(base_data)==base
    import native_redraw
    base_data,redraw_record=native_redraw.apply(base_data,record['game'])
    import graphics
    graphics.write_stage_atlases(base_data,record['game'])
    graphics_record=None
    if args.graphics:
        base_data,scenes,graphics_record=graphics.apply(args.graphics,base_data,scenes,record['game'])
    else:
        (OUT/'graphics-import.json').unlink(missing_ok=True)
    payload=base_data+scenes+(OUT/'AUDIO.DAT').read_bytes()
    payload+=bytes((-len(payload))%512)
    (OUT/'WOLF.DAT').write_bytes(payload)
    header=(OUT/'assets.h').read_text()
    import re
    header=re.sub(r'#define OW_ASSET_BYTES \d+UL',f'#define OW_ASSET_BYTES {len(payload)}UL',header)
    header=re.sub(r'^#define OW_(?:(?:DEATH|PRESENT)_OFFSET|PRESENT_CARDS|INTRO_BYTES).*\n','',header,flags=re.M)
    presentation=json.loads((ROOT/'assets/presentation/source.json').read_text())
    if graphics_record:
        presentation.update({k:graphics_record[k]for k in ('intro_stream_bytes','intro_max_changed_rows','intro_max_changed_bytes')})
        presentation['payload_bytes']=len(scenes)
    intro=presentation['intro_stream_bytes']
    cards=presentation['scene_count']
    assert cards==40 and presentation['scene_stride']==7680
    assert intro<=0xa000 and cards*7680+((intro+63)//64)*64<=len(scenes),'Intro must fit below SPI audio'
    (OUT/'assets.h').write_text(header+f'#define OW_PRESENT_OFFSET {base}UL\n#define OW_PRESENT_CARDS {cards}\n#define OW_INTRO_BYTES {intro}\n')
    with (OUT/'audio_assets.h').open('a') as f:f.write(f'#define OW_AUDIO_OFFSET {base+len(scenes)}UL\n')
    (OUT/'wolf_build.inc').write_text(f'#define WOLF_AUDIO_OFFSET {61952+base+len(scenes)}\n#define WOLF_AUDIO_END {40960+audio["payload_bytes"]}\n#define WOLF_UZE_BYTES {61952+len(payload)}\n')
    assembly=sorted((ROOT/'src/asm').glob('*.s'))
    compatible=['src/game.h','src/input.h','src/net/network.h',
                'build/port/game_initial.h','build/port/game_stages.h','build/port/WOLF.DAT','build/port/game_native.inc','build/port/game_rom.inc',
                'build/port/game_avr.s','build/port/game_avr_data.s','build/port/wolf_build.inc','build/port/hud_data.s','src/video/scanout.s','src/video/hud_scanout.s','src/video/videoMode.def.h']
    compatible += ['src/video/sync_uart.s','src/video/uartFast.s','src/video/coproc_mixer.inc','build/port/audio_data.s']+[str(p.relative_to(ROOT)) for p in assembly]
    imported=json.loads((ROOT/'src/asm/reference_import.json').read_text())
    assert imported['api_sha256']==hashlib.sha256((OUT/'game_api.inc').read_bytes()).hexdigest(),'Update assembly world entry indices after changing the core API'
    compatibility=hashlib.sha256(b''.join((ROOT/name).read_bytes() for name in compatible)).digest()[:4]
    (OUT/'game_compat.h').write_text('#pragma once\n'+''.join(f'#define OW_COMPAT_{i} {value}\n' for i,value in enumerate(compatibility)))
    pixels=[]
    for i in range(64):
        pixels+=['mov ZL,r10','swap ZL','andi ZL,15',
                 'ld r17,X+','and r17,r12','or ZL,r17','ld r16,Z','out VIDEO_PORT,r16',
                 'mov ZL,r10','andi ZL,15','in r10,_SFR_IO_ADDR(SPDR)',
                 'out _SFR_IO_ADDR(SPDR),r2','ld r17,X+','and r17,r12','or ZL,r17',
                 'ld r16,Z','out VIDEO_PORT,r16','nop']
    (OUT/'pixels.inc').write_text('\n'.join(pixels)+'\n')
    flags=['-mmcu=atmega644','-Os','-flto','-g','-fno-common','-ffunction-sections','-fdata-sections',
           '-DF_CPU=28636360UL','-DWOLF_ASM=1','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'src/video'),
           '-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1','-DSOUND_MIXER=2','-DNO_CHANNELS=1',
           '-DAUDIO_OUT_HSYNC_CYCLES=208','-DAUDIO_OUT_VSYNC_CYCLES=260',
           '-DCUSTOM_SOUND_MIXER=1','-DUART=3','-DUART_RX_BUFFER_SIZE=128','-DUART_TX_BUFFER_SIZE=32',
           '-DCONTROLLERS_VSYNC_READ=0','-DSNES_MOUSE=0','-DPF_USE_LSEEK=1',
           '-I'+str(ROOT/'vendor/petitfatfs'),'-I'+str(KERNEL),'-I'+str(ROOT/'src'),'-I'+str(ROOT/'vendor/uzenet'),'-I'+str(OUT)]
    # Keep kernel state out of the palette's 256-byte-aligned BSS section.
    # Otherwise 25 bytes following the palette consume a second whole page.
    core=OUT/'uzeboxVideoEngineCore.s'
    core.write_text((KERNEL/'uzeboxVideoEngineCore.s').read_text().replace('.section .bss','.section .bss.kernel,"aw",@nobits'))
    # Fixed-cycle RAM accesses leave SPIF set. Clear the observed status/data
    # before a polled SD transaction, even with an unpatched external SDK.
    diskio=OUT/'diskio.c'
    disk_source=(KERNEL/'petitfatfs/diskio.c').read_text()
    if '(void)SPSR;' not in disk_source:
        marker='\tif (cmd & 0x80)'
        assert disk_source.count(marker)==1,'Review changed SDK SD command entry'
        disk_source=disk_source.replace(marker,'\t(void)SPSR;\n\t(void)SPDR;\n\n'+marker,1)
    diskio.write_text(disk_source)
    flags+=['-I'+str(KERNEL/'petitfatfs')]
    sources=[core,KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',
             ROOT/'src/video/sync_uart.s',ROOT/'vendor/petitfatfs/pff.c',diskio,
             ROOT/'src/spiram.s',
             ROOT/'vendor/uzenet/un_minimal_avr.S',ROOT/'vendor/uzenet/un_pad.c',
             *assembly,OUT/'game_avr.s',OUT/'game_avr_data.s',OUT/'hud_data.s',OUT/'audio_data.s']
    assert not any(s.suffix=='.c' and s.is_relative_to(ROOT/'src') for s in sources),'Game runtime must be assembly'
    from relax_foreground import ForegroundRelaxation
    relaxation=ForegroundRelaxation(OUT)
    objects=[];foreground={}
    for i,s in enumerate(sources):
        obj=OUT/f'{i}-{s.stem}.o';objects.append(obj)
        extra=['-x','assembler-with-cpp'] if s.suffix.lower()=='.s' else ['-std=gnu99','-Wall','-Wextra']
        if s.is_relative_to(ROOT/'src'):extra+=['-Werror']
        # Share only straight-line foreground sequences; never scanout or IRQ code.
        compact_source=s
        if s.stem in ('frontend','world','scenery','aim','network'):
            from compact_native import compact
            compact_dir=OUT/'compact';compact_dir.mkdir(exist_ok=True)
            compact_source=compact_dir/s.name
            stamp=OUT/('compact-'+s.stem+'.sha256')
            digest=hashlib.sha256(s.read_bytes()+(ROOT/'tools/compact_native.py').read_bytes()).hexdigest()
            if not compact_source.exists() or not stamp.exists() or stamp.read_text()!=digest:
                compact_source.write_text('\n'.join(compact(s.read_text().splitlines(),prefix='wolf_'+s.stem+'_shared',limit=128))+'\n')
                stamp.write_text(digest)
        prepared=relaxation.prepare(compact_source)
        command=['avr-gcc',*flags,*extra,'-c',prepared,'-o',obj]
        run(command)
        if prepared!=s:foreground[prepared]=command
    elf=OUT/'OPWOLF.elf'
    link=['avr-gcc','-mmcu=atmega644','-Os','-flto','-Wl,--gc-sections,--undefined=wolf_rom_identity,--defsym=wolf_scenery_pending=__bss_start+128,--defsym=wolf_scenery_phase=__bss_start+132,-Map='+str(OUT/'OPWOLF.map'),*objects,'-o',elf]
    for attempt in range(5):
        run(link)
        symbols={p[2]:int(p[0],16)for line in run(['avr-nm','-n',elf]).splitlines()if len(p:=line.split())==3}
        relaxation.verify(symbols)
        changed=relaxation.update(symbols)if attempt<4 else []
        if not changed:break
        for path in changed:run(foreground[path])
    assert symbols['__bss_start']+133<=symbols['wolf_hud0'], 'Cache must precede HUD in the zeroed gap'
    assert symbols['wolf_hud0']+85<=symbols['wolf_palette'], 'Cache and HUD must fit palette alignment gap'
    assert symbols['uart_rx_buf']%256==0, 'PCM ring addressing requires its aligned page'
    assert symbols['um_session_reusable']-symbols['wolf_cp_packet']==75, 'Offline packet must overlap only inactive online workspace'
    assert audio['payload_bytes']<=16384, 'Audio must fit its SPI bank-one reserve'
    print('Foreground short calls',len(relaxation.short))
    (OUT/'OPWOLF.sym').write_text(run(['avr-nm','-n',elf]))
    for fmt,suffix in [('ihex','hex'),('binary','bin')]:run(['avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'OPWOLF.{suffix}'])
    size=run(['avr-size','-A',elf]);print(size)
    sections={r.split()[0]:int(r.split()[1]) for r in size.splitlines() if r.startswith('.')}
    flash=sections.get('.text',0)+sections.get('.data',0);sram=sections.get('.data',0)+sections.get('.bss',0)
    assert flash<=61440,flash
    assert sram<=3328,('Less than 768 byte stack reserve',sram)
    metadata=OUT/'gameinfo.properties'
    if (ROOT/'icon.raw').exists():(OUT/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
    metadata.write_text((ROOT/'gameinfo.properties').read_text())
    packrom=Path(os.environ.get('PACKROM',str(UZEBOX/'tools/packrom/packrom')))
    log=run([packrom,'OPWOLF.hex','OPWOLF.UZE',metadata.name],cwd=OUT)
    (OUT/'packrom.log').write_text(log)
    uze=(OUT/'OPWOLF.UZE').read_bytes();payload=(OUT/'WOLF.DAT').read_bytes();program=(OUT/'OPWOLF.bin').read_bytes()
    assert uze[:6]==b'UZEBOX' and uze[61952:]==payload
    assert len(uze)==61952+len(payload)
    assert uze[512:512+len(program)]==program
    assert uze[512+len(program):61952]==b'\xff'*(61440-len(program))
    assert struct.unpack_from('<I',uze,8)[0]==len(program)
    assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)&0xffffffff
    assert struct.unpack_from('<I',uze,405)[0]==len(payload)
    identity=b'UZROMID1'+release['room_rom_id'].encode('ascii')+struct.pack('<I',release['build'])
    assert program.count(b'UZROMID1')==1 and identity in program
    destination=args.output if args.output else ROOT/'default/OPWOLF.UZE'
    destination.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(OUT/'OPWOLF.UZE',destination)
    record={'flash_bytes':flash,'static_sram_bytes':sram,'stack_reserve_bytes':4096-sram,
            'foreground_short_calls':len(relaxation.short),
            'dependency_bytes':len(payload),'dependency_offset':61952,'uze_bytes':len(uze),
            'gameplay_compatibility':compatibility.hex(),'official_rom':release,
            'uzenet_client':json.loads((ROOT/'vendor/uzenet/snapshot.json').read_text()),
            'uze_sha256':hashlib.sha256(uze).hexdigest(),'package_verified':True,'hardware_tested':False,
            'runtime_language':'AVR assembly',
            'game_assembly_modules':[str(s.relative_to(ROOT)) for s in sources if s.suffix.lower()=='.s' and s.is_relative_to(ROOT)],
            'external_c_dependencies':[str(s) for s in sources if s.suffix=='.c'],
            'audio':{'source':'Supplied NES ROM sound driver','embedded_spi_bytes':audio['payload_bytes'],'cue_count':len(audio['cues']),'sequencer_hz':60,
                     'synthesis':'Local: optional 2x ESP APU with filtering; automatic Contra DDS fallback. Uzenet: Contra DDS plus direct DAC bias.',
                     'coproc_bootstrap_baud':3579545,'coproc_pcm_baud':275350,'online_enhanced_audio':False},
            'presentation':presentation,'graphics_import':graphics_record,'native_redraw':redraw_record,
            'status':'Assembly six-mission campaign with SMS presentation and NES-derived audio; see matching timing reports'}
    (OUT/'build.json').write_text(json.dumps(record,indent=2)+'\n');print(json.dumps(record,indent=2))
    for name in ('checks.json','native-redraw-checks.json','hybrid-video-checks.json','raster-checks.json','cursor-checks.json','sprite-checks.json',
                 'network-checks.json','game-avr-checks.json','assembly-coop-checks.json','assembly-input-checks.json','assembly-clear-checks.json',
                 'spi-timing-checks.json','controller-timing-checks.json','network-mouse-checks.json','network-mouse-0.json','network-mouse-1.json','network-mouse-2.json','mode-menu-checks.json','retry-graphics-checks.json','options-checks.json','vertical-uart-checks.json','network-lifecycle-checks.json','storage-checks.json',
                 'presentation-checks.json','pause-continue-checks.json','controls-checks.json','death-debug-checks.json','warning-reference-checks.json','performance.json','endurance-checks.json','mouse-performance.json','profile-current.json','campaign-avr-checks.json','campaign-rescue-avr-checks.json','campaign-sprite-checks.json','campaign-network-checks.json','campaign-performance.json','audio-checks.json','audio-timing-checks.json','audio-synthesis-checks.json','audio-combat-checks.json'):
        path=OUT/name
        if path.exists() and json.loads(path.read_text()).get('uze_sha256')!=record['uze_sha256']:
            path.unlink()
if __name__=='__main__':main()
