"""Build isolated all-map resident candidates without changing default releases."""
from pathlib import Path
import argparse,binascii,hashlib,json,re,subprocess,os,struct,zlib

ROOT=Path(__file__).resolve().parents[1]
TC=Path(os.environ.get('AVR_BIN','/home/datastream/toolchains/avr-gcc-7.3/bin'))
SLOT=0x2000

def run(args,cwd,log):
    subprocess.run(list(map(str,args)),cwd=cwd,stdout=log,stderr=subprocess.STDOUT,check=True)

def linker(network=False,midi=False,coproc=False):
    text=(ROOT/'resident/avr5-base.ld').read_text()
    at='    *(.progmem*)'
    assert at in text
    text=text.replace(at,'''    KEEP(*(.mbresident.text))
    KEEP(*(.mbresident.restore))
    KEEP(*(.mbresident.palette))
    uzeboxVideoEngineCore.o(.text .text.*)
    soundMixerSpiRamAdpcm4.o(.text .text.* .progmem*)
    spiram.o(.text .text.*)
    bootlib_min.o(.text .text.*)
    __resident_flash_end = .;
    ASSERT(. <= 0x2000, "resident prefix overflow");
    . = 0x2000;
    KEEP(*(.mbslot.entry))
    *(.mbslot.helpers)
'''+at,1)
    # Reserve the raster, mixer, dispatch and IRQ-visible state at fixed SRAM
    # addresses. The remaining data/bss belongs to the replaceable program.
    text=text.replace('  .data          :','''  .resident_bss 0x800100 (NOLOAD) :
  {
    __resident_bss_start = .;
    uzeboxVideoEngineCore.o(.bss)
    soundMixerSpiRamAdpcm4.o(.bss)
    KEEP(*(.bss.free_tile_index))
    KEEP(*(.bss.mb_mix))
    KEEP(*(.bss.uart_rx_buf))
    KEEP(*(.bss.uart_rx_head))
    KEEP(*(.bss.uart_rx_tail))
    KEEP(*(.bss.uart_tx_buf))
    KEEP(*(.bss.uart_tx_head))
    KEEP(*(.bss.uart_tx_tail))
    KEEP(*(.mbresident.bss))
    __resident_bss_end = .;
  } > data
  .data 0x800e10 :''',1)
    # The compiler driver normally fixes .data at 0x100. The prototype linker
    # supplies its own address after the immutable IRQ state instead.
    text+='\nASSERT(__data_load_end <= 0xf000, "application overlaps bootloader");\n'
    text+='ASSERT(__bss_end <= 0x801040, "less than 192 bytes of stack");\n'
    text+='ASSERT(__resident_bss_end <= 0x800e10, "resident SRAM overflow");\n'
    if network:
        text=text.replace('0x800e10','0x800e24')
        text=text.replace('    __resident_flash_end = .;', '    KEEP(*(.mbresident.uart))\n    un_minimal_avr.o(.text.um_abort .text.um_start .text.um_flow .text.um_crc8 .text.um_request .text.um_retry .text.um_cancel)\n    __resident_flash_end = .;')
    if midi:
        text=text.replace('soundMixerSpiRamAdpcm4.o(.text .text.* .progmem*)','KEEP(*(.mbresident.midi))')
        text=text.replace('soundMixerSpiRamAdpcm4.o(.bss)','uzeboxSoundEngineCore.o(.bss)')
        text=text.replace('0x2000','0x1400').replace('0x800e24','0x800e16')
    if coproc:
        text=text.replace('soundMixerSpiRamAdpcm4.o(.text .text.* .progmem*)','soundMixerCoproc.o(.text .text.* .progmem*)')
        text=text.replace('soundMixerSpiRamAdpcm4.o(.bss)','soundMixerCoproc.o(.bss)')
        text=text.replace('    KEEP(*(.bss.mb_mix))\n','')
        text=text.replace('0x2000','0x1800').replace('0x800e24','0x800e64')
    return text

def main():
    global TC,SLOT
    p=argparse.ArgumentParser();p.add_argument('--midi',action='store_true');p.add_argument('--midi-audio',action='store_true',help='rebuild MIDI title and embed current MUSIC.DAT');p.add_argument('--coproc',action='store_true',help='build UzeNet Coprocessor edition (SNES BRR4 APU + Voice Chat, 128 KiB SPI RAM)');p.add_argument('--measure',action='store_true');p.add_argument('--frontend-only',action='store_true');p.add_argument('--package-only',action='store_true');p.add_argument('--maps',nargs='+',type=int,default=list(range(29)));p.add_argument('--relink',action='store_true');p.add_argument('--network',action='store_true');p.add_argument('--pipeline',action='store_true');a=p.parse_args()
    assert not (a.midi and a.coproc), 'Cannot combine --midi and --coproc'
    assert not a.midi_audio or a.midi
    # Every current MIDI build consumes the regenerated stream offsets. Its
    # parent/cache must therefore be rebuilt together, even without the flag.
    a.midi_audio=a.midi
    if a.coproc:
        a.pipeline=True
    if a.pipeline:
        a.network=True
    if a.network and not os.environ.get('AVR_BIN'):TC=Path('/home/datastream/toolchains/avr-gcc-16.1.0-x64-linux/bin')
    if a.midi:
        assert a.pipeline, 'MIDI resident builds require --pipeline'
        SLOT=0x1400
    if a.coproc:
        SLOT=0x1800
    assert not a.measure or set(a.maps)!=set(range(29)), 'Measurement links cannot be packaged'
    filename='MGABMBCP.UZE' if a.coproc else ('MGABMBER.UZE' if a.midi else 'MGABMB4X.UZE')
    base_filename='MGABMBER.UZE' if a.coproc else filename
    audio_service='MbCoprocVsyncService' if a.coproc else ('ProcessMusic' if a.midi else 'MbAdpcmVsyncService')
    assert set(a.maps)<=set(range(29))
    variant='resident-network-pipeline' if a.pipeline else ('resident-network' if a.network else 'resident-allmaps')
    workprefix='.resident-network-pipeline-map' if a.pipeline else ('.resident-network-map' if a.network else '.resident-prototype-map')
    if a.midi:
        variant='resident-midi-network-pipeline'
        workprefix='.resident-midi-network-pipeline-map'
    if a.coproc:
        variant='resident-coproc-network-pipeline'
        workprefix='.resident-coproc-network-pipeline-map'
    extra_options=' -DMB_NET_PIPELINE=1' if a.pipeline else ''
    database='0x800e24' if a.network else '0x800e10'
    if a.midi:extra_options+=' -DMB_RESIDENT_MIDI=1 -DMB_RESIDENT_SLOT=0x1400 -DMB_RESIDENT_DATA_BASE=0x0e16'
    if a.midi:database='0x800e16'
    if a.coproc:
        extra_options+=' -DMB_RESIDENT_COPROC=1 -DMB_RESIDENT_SLOT=0x1800 -DMB_RESIDENT_DATA_BASE=0x0e64'
        database='0x800e64'
    out=ROOT/'build'/variant;out.mkdir(parents=True,exist_ok=True)
    protected={str(q):hashlib.sha256(q.read_bytes()).hexdigest() for q in [ROOT/'default/MGABMBER.UZE',ROOT/'default/MGABMB4X.UZE']}
    original=(ROOT/'default'/base_filename).read_bytes()
    assert len(original)%512==0
    coproc_audio=b''
    if a.coproc:
        # Base 30 ROM slots (3630 sectors) + 156 graphics asset sectors (skipping
        # the 72 dead legacy MIDI MUSIC.DAT sectors!) + 5 BL6 custom loading screen
        # sectors (2,560 B) = 3791 sectors.
        roms_bytes=30*121*512
        gfx_start=(30*121+72)*512
        gfx_end=(30*121+228)*512
        assert len(original)>=gfx_end
        bl6_load=(ROOT/'data/BL6LOAD.DAT').read_bytes()
        assert len(bl6_load)==5*512, f'BL6LOAD.DAT must be 2560 bytes, got {len(bl6_load)}'
        original=original[:roms_bytes]+original[gfx_start:gfx_end]+bl6_load
        coproc_audio=(ROOT/'data/COPROC_AUDIO.DAT').read_bytes()
        coproc_audio=coproc_audio.ljust(((len(coproc_audio)+511)//512)*512,b'\x00')
    arena0_sector=len(original)//512
    metadata_sector=arena0_sector+(121 if a.midi else (len(coproc_audio)//512 if a.coproc else 0))
    for m in ([] if a.package_only else ([29] if a.frontend_only else a.maps+([29] if a.midi and set(a.maps)==set(range(29)) else []))):
        work=ROOT/f'{workprefix}{m}';work.mkdir(exist_ok=True)
        link_script=linker(a.network,a.midi,a.coproc)
        if a.measure:link_script=link_script.replace('ASSERT(__data_load_end <= 0xf000, "application overlaps bootloader");','')
        (work/'resident.ld').write_text(link_script)
        palette=(ROOT/'data/graphics/pallet.inc').read_text().split('#if MAP == 20')[0]
        palette+=(ROOT/'data/graphics/map20/specialpalette.inc').read_text()
        values=re.findall(r'^\s*(0x[0-9a-fA-F]+)\s*,',palette,re.M)
        (work/'palette.S').write_text('.section .mbresident.palette,"a",@progbits\n.global pallet\npallet:\n.byte '+','.join(values)+'\n')
        wave_option=' -DMB_ALT_RHYTHM_WAVE=22'if a.midi else ''
        with (work/'build.log').open('w') as log:
            args=['make','-f',ROOT/'default/Makefile',f'AVR_BIN={TC}/',f'ADPCM={int(not a.midi and not a.coproc)}',f'COPROC={int(a.coproc)}',f'MAP={0 if m==29 else m}',f'MB_NET_TEST={int(a.network)}',f'DEMO_OPTIONS=-DMAP={0 if m==29 else m} -DMB_RESIDENT_PROTOTYPE=1 -fno-common{extra_options}{wave_option}{f" -DMB_MIDI_ARENA0_SECTOR={arena0_sector}" if a.midi else ""}{" -DMB_RESIDENT_FRONTEND=1" if m==29 else ""}{" -fno-inline-functions-called-once" if a.network and not a.pipeline else ""}','-o','../data/graphics/.generated.stamp']
            # Every map gets owned objects; the production build is untouched.
            if not a.relink:run(args+['clean-map'],work,log)
            objects='uzeboxVideoEngineCore.o uzeboxCore.o uzeboxVideoEngine.o bootlib_min.o spiram.o bootfs.o main.o previewstream.o soundMixerSpiRamAdpcm4.o adpcm4_audio.o uart_ring.o'.split()
            if a.midi:objects=objects[:-3]+['uzeboxSoundEngine.o','uzeboxSoundEngineCore.o','musicstream.o','uart_ring.o']
            if a.coproc:objects=objects[:-3]+['soundMixerCoproc.o','coproc_link.o','coproc_voice.o','coproc_chat.o','coproc_audio.o','uart_ring.o']
            if a.network:objects+=['un_minimal_avr.o']
            if not a.relink:run(args+objects,work,log)
            if a.midi and not a.relink:
                from sprite_banks import build_bank
                build_bank(ROOT,work,TC,m,log)
            for src,obj in [(ROOT/'resident/entry.S','resident_entry.o'),(work/'palette.S','palette.o'),(ROOT/'resident/loader.S','resident_loader.o'),(ROOT/'resident/restore_background.S','resident_restore.o')]:
                run([TC/'avr-gcc','-mmcu=atmega644',f'-DMAP={0 if m==29 else m}',*(['-DMB_RESIDENT_FRONTEND=1'] if m==29 else []),f'-DMB_NET_TEST={int(a.network)}',f'-DMB_METADATA_SECTOR={metadata_sector}',*(['-DMB_RESIDENT_MIDI=1','-DMB_RESIDENT_SLOT=0x1400','-DMB_RESIDENT_DATA_BASE=0x0e16'] if a.midi else []),*(['-DMB_RESIDENT_COPROC=1','-DMB_RESIDENT_SLOT=0x1800','-DMB_RESIDENT_DATA_BASE=0x0e64'] if a.coproc else []),'-I',ROOT/'kernel','-I',ROOT/'resident','-x','assembler-with-cpp','-Wa,-mno-link-relax','-c',src,'-o',obj],work,log)
            run(['python3',ROOT/'tools/verify_asm_norelax.py','resident_entry.o','resident_loader.o','resident_restore.o','uzeboxVideoEngineCore.o',('soundMixerCoproc.o' if a.coproc else ('uzeboxSoundEngineCore.o' if a.midi else 'soundMixerSpiRamAdpcm4.o')),'bootlib_min.o','spiram.o'],work,log)
            run([TC/'avr-gcc','-mmcu=atmega644','-nostartfiles','-flto','-mrelax',f'-Wl,--gc-sections,--undefined=main,--undefined=Initialize,--undefined=VideoModeVsync,--undefined={audio_service}',
                 f'-Wl,--wrap=VideoModeVsync,--wrap={audio_service}',f'-Wl,--section-start=.data={database}','-Wl,-T,resident.ld,-Map=resident.map','resident_entry.o','resident_loader.o','resident_restore.o','palette.o',*objects,'-o','resident.elf'],work,log)
            run([TC/'avr-objcopy','-O','binary','-R','.eeprom','resident.elf','resident.bin'],work,log)
        print('Built',m,(work/'resident.bin').stat().st_size,flush=True)
    if not a.frontend_only and set(a.maps)==set(range(29)):
        title=None
        if a.midi_audio:
            from shutil import copy2
            title_work=ROOT/'.resident-midi-title';title_work.mkdir(exist_ok=True)
            copy2(ROOT/'default/Makefile.intro',title_work/'Makefile.intro')
            uzebin=Path(os.environ.get('UZEBIN_DIR',str(ROOT.parent.parent/'bin')))
            if not (uzebin/'packrom').is_file():uzebin=Path.home()/'dev/uzebox-master/bin'
            with(title_work/'build.log').open('w')as log:
                run(['make','-f','Makefile.intro','ADPCM=0',f'AVR_BIN={TC}/',f'UZEBIN_DIR={uzebin}/',
                     *sum((['-o','../data/'+n]for n in ['intro_tiles.inc','title_mode1.inc','loading_mode1.inc','intro_anim.inc']),[]),'all'],title_work,log)
            title=(title_work/'MBINTRO.UZE').read_bytes()
            assert len(title)<=61952 and title[:6]==b'UZEBOX'
            replacement=bytearray(original)
            replacement[:61952]=title.ljust(61952,b'\xff')
            music=(ROOT/'data/MUSIC.DAT').read_bytes();assert len(music)<=72*512
            at=30*61952;replacement[at:at+72*512]=music.ljust(72*512,b'\0')
            original=bytes(replacement)
        if a.coproc:
            from shutil import copy2
            title_work=ROOT/'.resident-coproc-title';title_work.mkdir(exist_ok=True)
            copy2(ROOT/'default/Makefile.intro',title_work/'Makefile.intro')
            uzebin=Path(os.environ.get('UZEBIN_DIR',str(ROOT.parent.parent/'bin')))
            if not (uzebin/'packrom').is_file():uzebin=Path.home()/'dev/uzebox-master/bin'
            with(title_work/'build.log').open('w')as log:
                run(['make','-f','Makefile.intro','ADPCM=0','COPROC=1',f'AVR_BIN={TC}/',f'UZEBIN_DIR={uzebin}/',
                     *sum((['-o','../data/'+n]for n in ['intro_tiles.inc','title_mode1.inc','loading_mode1.inc','intro_anim.inc']),[]),'all'],title_work,log)
            title=(title_work/'MBCPINTRO.UZE').read_bytes()
            assert len(title)<=61952 and title[:6]==b'UZEBOX'
            replacement=bytearray(original)
            replacement[:61952]=title.ljust(61952,b'\xff')
            original=bytes(replacement)
        programs=[(ROOT/f'{workprefix}{m}/resident.bin').read_bytes().ljust(61440,b'\xff') for m in range(30 if a.midi else 29)]
        assert all(p[:SLOT]==programs[0][:SLOT]for p in programs), 'resident prefix differs between maps'
        packed=bytearray(original)
        if a.midi:packed+=b'\xff'*61952
        if a.coproc:packed+=coproc_audio
        report={'stage':variant+'-candidate','network':a.network,'pipeline':a.pipeline,'edition':'coproc' if a.coproc else ('midi' if a.midi else 'ex'),'data_base':int(database,16),'compiler_bin':str(TC),'compiler_version':subprocess.check_output([TC/'avr-gcc','--version'],text=True).splitlines()[0],'production_release_modified':False,'maps':[],
                'resident_prefix_bytes':SLOT,'metadata_first_sector':metadata_sector,'arena0_sector':arena0_sector if a.midi else 121,'frontend_id':29 if a.midi else None,'boot_helper_addresses':([0xff8c,0xffaa] if a.network else [0xff8c])}
        metadata=[]
        sprite_payload=bytearray();sprite_offsets={};sprite_rows=[]
        sprite_first_sector=(len(packed)+len(programs)*512)//512
        for m,program in enumerate(programs):
            at=(m+1)*61952
            source_at=at
            if a.midi and m==0:at=len(original)
            if a.midi and m==29:at=61952;source_at=61952
            header=bytearray(original[source_at:source_at+512])
            struct.pack_into('<I',header,8,61440)
            struct.pack_into('<I',header,334,zlib.crc32(program))
            struct.pack_into('<I',header,405,0)
            packed[at:at+61952]=header+program
            meta=bytearray(b'\xff'*512)
            meta[:8]=b'MBR1'+bytes([m,240,SLOT//256,1])
            if a.midi:
                bank=(ROOT/f'{workprefix}{m}/sprites.bin').read_bytes()
                padded=bank.ljust(((len(bank)+511)//512)*512,b'\x00')
                if padded not in sprite_offsets:
                    sprite_offsets[padded]=sprite_first_sector+len(sprite_payload)//512
                    sprite_payload+=padded
                sector=sprite_offsets[padded]
                struct.pack_into('<HBBHH',meta,8,sector,len(padded)//512,1,binascii.crc_hqx(padded,0xffff),len(bank))
                sprite_rows.append({'map':m,'source_sector':sector,'bytes':len(bank),'padded_bytes':len(padded),'sha256':hashlib.sha256(bank).hexdigest()})
            for page in range(240):struct.pack_into('<H',meta,16+page*2,binascii.crc_hqx(program[page*256:(page+1)*256],0xffff))
            struct.pack_into('<H',meta,510,binascii.crc_hqx(meta[:510],0xffff))
            metadata.append(meta)
            report['maps'].append({'map':m,'program_bytes':(ROOT/f'{workprefix}{m}/resident.bin').stat().st_size,'sha256':hashlib.sha256(program).hexdigest()})
        for meta in metadata:packed+=meta
        packed+=sprite_payload
        if a.midi:report.update(sprite_cache_bank=1,sprite_cache_base=0xd100,sprite_banks=sprite_rows,sprite_payload_bytes=len(sprite_payload),unique_sprite_banks=len(sprite_offsets))
        dependency=out/'prototype.dat';dependency.write_bytes(packed[61952:])
        parent=out/'parent.uze';parent.write_bytes(original[:61952])
        properties=out/'prototype.properties'
        properties.write_text('name=MegaBomber '+('Coproc ' if a.coproc else ('MIDI ' if a.midi else 'EX '))+'Resident '+('Network' if a.network else 'Prototype')+f'\nauthor=LEE WEBER (D3THADD3R)\nyear=2026\nesp8266=default\nspiram={2 if (a.midi or a.coproc) else 64}\ndependency=prototype.dat\n')
        uzebin=Path(os.environ.get('UZEBIN_DIR',str(ROOT.parent.parent/'bin')))
        if not (uzebin/'packrom').is_file():uzebin=Path.home()/'dev/uzebox-master/bin'
        with(out/'packrom.log').open('w')as log:run([uzebin/'packrom','parent.uze',filename,'prototype.properties'],out,log)
        package=(out/filename).read_bytes()
        assert package[61952:]==packed[61952:]
        assert struct.unpack_from('<I',package,405)[0]==len(package)-61952
        assert package[30*61952:len(original)]==original[30*61952:], 'cached assets changed'
        inputs={ROOT/'resident/build.py',ROOT/'resident/entry.S',ROOT/'resident/loader.S',ROOT/'resident/restore_background.S',ROOT/'resident/boot_contract.inc',ROOT/'resident/browser_boot_contract.inc',ROOT/'resident/avr5-base.ld',ROOT/'default/Makefile'}
        if a.midi:inputs.update(ROOT/name for name in ['resident/sprite_banks.py','data/music/approved_sfx_round2.json','data/music/menu_title_tones.json','data/music/menu_title_envelopes.json','data/music/menu_title_tuning.json','data/music/menu_melody.json'])
        if a.midi_audio:
            inputs.update([ROOT/'intro_main.c',ROOT/'default/Makefile.intro',ROOT/'data/MUSIC.DAT',ROOT/'data/music_stream.inc',ROOT/'data/intro_tiles.inc',ROOT/'data/title_mode1.inc',ROOT/'data/loading_mode1.inc',ROOT/'data/intro_anim.inc'])
        if a.coproc:
            inputs.update([ROOT/'intro_main.c',ROOT/'default/Makefile.intro',ROOT/'data/COPROC_AUDIO.DAT',ROOT/'data/coproc_audio.inc'])
        for m in range(30 if a.midi else 29):
            work=ROOT/f'{workprefix}{m}'
            for dep in (work/'dep').glob('*.d'):
                for name in dep.read_text().replace('\\\n',' ').split(':',1)[1].split():
                    q=(work/name).resolve()
                    if q.is_file() and q.is_relative_to(ROOT):inputs.add(q)
        report.update(single_deployment_file=filename,package_sha256=hashlib.sha256(package).hexdigest(),
                      package_bytes=len(package),source_release_sha256=protected[str(ROOT/'default'/base_filename)],
                      cached_asset_tail_unchanged=not a.midi_audio and not a.coproc,cached_graphics_tail_unchanged=True,music_cache_updated=a.midi_audio or a.coproc,intro_rebuilt=a.midi_audio or a.coproc,
                      coproc_audio_bytes=len(coproc_audio) if a.coproc else 0,
                      title_sha256=hashlib.sha256(title).hexdigest()if title else None,
                      source_sha256={str(q.relative_to(ROOT)):hashlib.sha256(q.read_bytes()).hexdigest()for q in sorted(inputs)},
                      changed_pages=sum(x!=y for x,y in zip([programs[0][i:i+256]for i in range(0,61440,256)],[programs[1][i:i+256]for i in range(0,61440,256)])))
        (out/'build-report.json').write_text(json.dumps(report,indent=2)+'\n')
        print('Packaged',out/filename,flush=True)
    for q,h in protected.items():assert hashlib.sha256(Path(q).read_bytes()).hexdigest()==h

if __name__=='__main__':main()
