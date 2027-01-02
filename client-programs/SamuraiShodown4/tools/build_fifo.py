"""Build the compressed-FIFO audio trial; publish separately after validation."""
import hashlib,json,re,struct,subprocess,zlib,os
os.environ["SFA2_HEIGHT"]="128"
os.environ["SFA2_AUDIO"]="1"
os.environ["SFA2_FIFO"]="1"
from pathlib import Path
import export_audio as assets
ROOT=assets.ROOT;OUT=assets.OUT
from export_frames import generate
generate(OUT)
super_blob=(ROOT/'assets/resources/combat/super-frames.bin').read_bytes()
super_offset=(OUT/'WALK.DAT').stat().st_size
# Precomputed original 5-bit RGB dimming, reduced to the shared DAC palette.
effect=(OUT/'super-background.bin').read_bytes()
assert len(effect)==25600
combat_blob=(ROOT/'assets/resources/combat/super-combat.bin').read_bytes()
combat_offset=super_offset+len(super_blob)
table_blob=bytearray();table_offsets={}
from export_fighter_tables import generate as generate_tables
fighter_blob,fighter_tables=generate_tables()
fighter_offset=combat_offset+len(combat_blob)+len(table_blob)
(OUT/"fighter_table_assets.h").write_text(f"#define FIGHTER_TABLES_OFFSET {fighter_offset}UL\n")
table_offsets={n:fighter_offset+fighter_tables[n]["offset"] for n in ("special_damage","special_variance","special_combo_defense")}
(OUT/"special_assets.h").write_text("".join(f"#define SPECIAL_TABLE_{n} {a}UL\n" for n,a in table_offsets.items()))
sagat_offset=fighter_offset+len(fighter_blob)
sagat_blob=(ROOT/"assets/resources/combat/sagat.bin").read_bytes()
(OUT/"sagat_assets.h").write_text(f"#define SAGAT_OFFSET {sagat_offset}UL\n")
from export_fighter_registry import generate as generate_registry
registry_meta=json.loads((OUT/"assets.json").read_text())
sagat_blob,registry_blob,registry=generate_registry(OUT,registry_meta,sagat_offset,sagat_blob)
registry_offset=sagat_offset+len(sagat_blob)
(OUT/"fighter_registry_assets.h").write_text(f"#define FIGHTER_REGISTRY_OFFSET {registry_offset}UL\n")
from export_presentation import generate as generate_presentation
presentation_offset=registry_offset+len(registry_blob)
presentation_blob=generate_presentation(OUT,presentation_offset)
from export_frontend import banners
from export_interactions import generate as generate_interactions
interaction_offset=presentation_offset+len(presentation_blob)
interaction_blob=generate_interactions(OUT,interaction_offset)
banner_offset=interaction_offset+len(interaction_blob)
banner_blob=banners(OUT,banner_offset)
from export_z_transition import generate as generate_z
z_offset=banner_offset+len(banner_blob);z_blob=generate_z(OUT)
effect_offset=z_offset+len(z_blob)
selection_blob=(OUT/'select-backgrounds.bin').read_bytes()
selection_offset=effect_offset+len(effect)
with (OUT/'WALK.DAT').open('ab') as f:f.write(super_blob+combat_blob+table_blob+fighter_blob+sagat_blob+registry_blob+presentation_blob+interaction_blob+banner_blob+z_blob+effect+selection_blob)
(OUT/'super_assets.h').write_text(f'#define SUPER_FRAMES_OFFSET {super_offset}UL\n#define SUPER_COMBAT_OFFSET {combat_offset}UL\n')
meta=json.loads((OUT/'assets.json').read_text());meta['presentation_offset']=presentation_offset;meta['presentation_bytes']=len(presentation_blob);meta['fighter_registry_offset']=registry_offset;meta['fighter_registry']=registry;meta['fighter_tables_offset']=fighter_offset;meta['fighter_tables']=fighter_tables;meta['sagat_offset']=sagat_offset;meta['sagat_bytes']=len(sagat_blob);meta['super_frames_offset']=super_offset;meta['super_frame_bytes']=len(super_blob);meta['special_table_offsets']=table_offsets;meta['super_combat_offset']=combat_offset;meta['super_combat_bytes']=len(combat_blob);meta['super_background_offset']=effect_offset;meta['super_background_bytes']=len(effect);meta['asset_bytes']=effect_offset+len(effect)
meta.update(selection_offset=selection_offset,selection_bytes=len(selection_blob),selection_resident_offset=meta['sprite_offset'],asset_bytes=selection_offset,z_offset=z_offset,z_bytes=len(z_blob))
meta.update(title_offset=selection_offset+len(registry)*25600,title_bytes=25600,title_source='build/reference-timing/presentation-0/000960')
(OUT/'assets.json').write_text(json.dumps(meta,indent=2))
p=OUT/'assets.h';p.write_text(f'#define SELECT_BG_OFFSET {meta["sprite_offset"]}UL\n#define SELECT_DISK_OFFSET {selection_offset}UL\n#define SUPER_BG_OFFSET {effect_offset}UL\n'+re.sub(r'#define WALK_ASSET_BYTES \d+UL',f'#define WALK_ASSET_BYTES {meta["asset_bytes"]}UL',p.read_text()))
with (OUT/'assets.h').open('a') as f:f.write(f'#define Z_BG_OFFSET {z_offset}UL\n')
import build_three_luts
BIN=Path(__import__('avr_toolchain').directory(ROOT));KERNEL=ROOT.parents[1]/'kernel'
pack=(OUT/'WALK.DAT').read_bytes()
assert meta['asset_bytes']<meta['audio_music_slot'],'Resident assets overlap music slot'
resident_bytes=meta['asset_bytes']
from export_archive import generate as generate_archive
generate_archive(OUT,meta)
from export_menu_ui import generate as generate_ui
meta=generate_ui(OUT,json.loads((OUT/'assets.json').read_text()),fresh=True)
from export_announcer_bank import generate as generate_announcer_bank
meta=generate_announcer_bank(OUT,meta,fresh=True)
# Rebuild the intro from explicit PNG/audio resources, including current UI.
import runpy
runpy.run_path(str(ROOT/'tools/export_fmv.py'))
from integrate_fmv_assets import generate as integrate_fmv
meta=integrate_fmv(OUT,meta)
pack=(OUT/'WALK.DAT').read_bytes()
from scanout_kernel import generate as generate_kernel
generate_kernel(OUT)
def tool(name,*args):
    try:return subprocess.check_output([str(BIN/(name+('.exe' if os.name=='nt' else ''))),*map(str,args)],text=True,stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as e:print(e.output);raise
# Keep aggregate arguments intact: AVR IPA scalar replacement exceeds the flash budget.
flags=['-mmcu=atmega644','-Os','-flto','-finline-limit=2','-fno-ipa-sra','-mcall-prologues','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT='+str(assets.HEIGHT),'-DSFA2_PLAYABLE='+os.environ.get('SFA2_PLAYABLE','1'),'-DVIDEO_MODE_PATH='+str(ROOT/'fifo_display').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
samsho4=os.environ.get('SAMSHO4_BUILD')=='1'
# SS4 needs every byte of program memory: these code-size options (measured on
# the weapons, CPU and Rage builds) save about 1.8 KB. Override with SAMSHO4_SIZE_CFLAGS.
# A later search on the full game (each option added or removed in turn, then
# again from the result) found 446 bytes more: priority register allocation
# (-252), no reassociation (-122), one LTO partition (-46), value-range
# propagation back on (-120 with the others), phiprop and bit-CCP off (-12).
SIZE_CFLAGS=os.environ.get('SAMSHO4_SIZE_CFLAGS','-mstrict-X -maccumulate-args -fno-inline-small-functions '
    '-fno-move-loop-invariants -fno-tree-dominator-opts -fno-tree-loop-im -fno-tree-tail-merge -fno-forward-propagate '
    '-fno-shrink-wrap -fno-ssa-phiopt -fno-tree-loop-ivcanon -fira-algorithm=priority -fno-tree-reassoc '
    '-flto-partition=none -fno-tree-phiprop -fno-tree-bit-ccp').split() if samsho4 else []
rom_name='SAMSHO4' if samsho4 else 'SFA2'
if samsho4:
    from samsho4_cpu_recovery import generate as generate_cpu_recovery
    generate_cpu_recovery(OUT)
    # The shared kernel otherwise probes and may format EEPROM at startup.
    flags+=['-DSAMSHO4_BUILD=1','-DNO_EEPROM_FORMAT=1']
    # Hand-written AVR assembly replaces these C functions on the console
    # (fifo_display/ss4_asm.S); the C stays as the native reference.
    ss4_asm=os.environ.get('SS4_ASM','1')=='1'
    flags+=['-DSS4_ASM='+('1' if ss4_asm else '0')]
network=os.environ.get('SFA2_NET','1')=='1'
flags+=['-DSFA2_NET='+str(int(network))]
rollback=network and os.environ.get('SFA2_ROLLBACK','1')=='1'
flags+=['-DSFA2_ROLLBACK='+str(int(rollback))]
flags+=['-DSFA2_ASM_NETWORK='+os.environ.get('SFA2_ASM_NETWORK','1')]
flags+=['-DSFA2_ASM_BUS='+os.environ.get('SFA2_ASM_BUS','1')]
if rollback:flags+=['-fno-tree-loop-optimize','-fno-move-loop-invariants']
if network:
    net=Path(os.environ.get('UZENET_FIRMWARE',str(ROOT.parents[2]/'uzenet-master/custom-firmware')))
    flags+=['-I'+str(net/'client'),'-I'+str(net/'include')]
    # Retain the salt; hashing the complete sources/assets separates rulesets.
    digest=hashlib.sha256(b'SFA2 lockstep 1\0')
    for path in sorted((ROOT/'fifo_display').glob('*')):
        if path.is_file():digest.update(path.name.encode()+b'\0'+path.read_bytes())
    digest.update(pack);digest.update(full_roster.encode() if 'full_roster' in globals() else os.environ.get('SFA2_FULL_ROSTER','0').encode())
    (OUT/'network_compat.h').write_text('#define SFA2_NET_COMPAT_BYTES '+','.join(map(str,digest.digest()[:4]))+'\n')
asm_default='1' if assets.HEIGHT==128 and os.environ.get('SFA2_PLAYABLE','1')=='1' else '0'
flags+=['-DSFA2_ASM_SPAN='+os.environ.get('SFA2_ASM_SPAN',asm_default)]
flags+=['-DSFA2_ASM_ROW='+os.environ.get('SFA2_ASM_ROW',asm_default)]
flags+=['-DSFA2_PIPELINED_BG='+os.environ.get('SFA2_PIPELINED_BG',asm_default)]
full_roster=os.environ.get('SFA2_FULL_ROSTER','0')
assert full_roster in ('0','1')
flags+=['-DSFA2_FULL_ROSTER='+full_roster]
(OUT/'build-profile.json').write_text(json.dumps(dict(full_roster=full_roster=='1',excluded=[] if full_roster=='1' else ['Rose','Sodom','Rolento']),indent=2))
flags+=['-DSPAN_BANNER_OFFSET='+re.search(r'#define BANNER_OFFSET (\d+)',(OUT/'frontend_assets.h').read_text())[1]]
from stream_diskio import generate as stream_diskio
stream_diskio(KERNEL,OUT,rom_name)
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',ROOT/'fifo_display/audio.c',ROOT/'fifo_display/haptics.c',ROOT/'fifo_display/bus.c',ROOT/'fifo_display/compositor.s',ROOT/'fifo_display/combat.S',KERNEL/'spiram.s',OUT/'pff.c',OUT/'diskio.c',ROOT/'fifo_display/main.c',ROOT/'fifo_display/game.c',ROOT/'fifo_display/fighter_tables.c',ROOT/'fifo_display/mixer/three.s']
if samsho4:
    # Arm the timer after startup. An already-pending compare would put the
    # first sync pulse outside the interrupt's latency compensation window.
    core=(KERNEL/'uzeboxCore.c').read_text()
    start=re.compile(r'(?m)^\tio_set\(TCCR1B,\(1<<WGM12\)\+\(1<<CS10\)\),[^\n]*\n\tio_set\(TIMSK1,\(1<<OCIE1A\)\),[^\n]*$')
    core,count=start.subn('\tio_set(TIMSK1,0),',core)
    assert count==1
    init='\tInitializeVideoMode();\n\n\tsei();'
    assert core.count(init)==1
    core=core.replace(init,'''\tInitializeVideoMode();
\tTIFR1=(1<<OCF1A)|(1<<OCF1B);
\tTIMSK1=(1<<OCIE1A);
\tTCCR1B=(1<<WGM12)|(1<<CS10);
\tsei();''')
    (OUT/'uzeboxCore.c').write_text(core)
    sources[1]=OUT/'uzeboxCore.c'
if network or (samsho4 and os.environ.get('SFA2_PLAYABLE','1')=='1'):
    kernel=(KERNEL/'uzeboxVideoEngineCore.s').read_text()
    if samsho4 and os.environ.get('SFA2_PLAYABLE','1')=='1':
        # A fixed callback avoids changing a two-byte ISR pointer in play.
        kernel,count=re.subn(r'(?m)^\tlds ZL,post_vsync_user_callback\+0\n(?:[^\n]*\n)*?\ticall$',r'\tcall CaptureInput',kernel)
        assert count==1
        # The sync interrupts' latency compensation counts a three-cycle jmp
        # in the vector table. Linker relaxation shortens a vector to rjmp
        # when its handler lies within 8 KiB, which made half the vertical
        # equalizing pulses six cycles short. Place the handlers after the
        # program's own code; the link is audited below.
        assert kernel.count('\n.section .text\n')==1
        kernel=kernel.replace('\n.section .text\n','\n.section .text.video_sync,"ax",@progbits\n')
    if network:
        assert kernel.count('sync_end:')==1
        # The outer VSync handler runs with interrupts enabled so equalizing
        # pulses can preempt it. Only the timer ISR's direct exits service UART.
        hook='sync_end:\n\tcall NetworkUartBlank\n'
        if samsho4:
            hook='\trjmp .Lss4_sync_restore\n'+hook+'.Lss4_sync_restore:\n'
        kernel=kernel.replace('sync_end:',hook)
    (OUT/'uzeboxVideoEngineCore.s').write_text(kernel)
    sources[0]=OUT/'uzeboxVideoEngineCore.s'
if network:
    sources += [ROOT/'fifo_display/network.c',ROOT/'fifo_display/network_core.S',net/'client/un_uart_avr.c',
                net/'client/un_minimal_avr.S',net/'client/un_pad.c']
if samsho4 and ss4_asm:
    from ss4_asm_offsets import generate as generate_asm_offsets
    generate_asm_offsets(OUT,lambda *args:tool('avr-gcc',*flags,'-std=gnu99','-fno-lto',*args))
    sources.append(ROOT/'fifo_display/ss4_asm.S')
objects=[]
sources.append(ROOT/'fifo_display/bus.S')
for source in sources:
    obj=OUT/(source.stem+('-asm' if source.name=='bus.S' else '')+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    # AVR forward propagation inflates this large state machine (~1.2 KiB).
    if source.name=='game.c':extra+=['-fno-tree-forwprop']
    if source.suffix=='.c':extra+=SIZE_CFLAGS
    if source.suffix.lower()=='.s' and source.name not in ('combat.S','network_core.S','bus.S','ss4_asm.S'):
        # Preserve scanout/mixer/SPI call widths while shortening C calls.
        # The labelled foreground RowCore call can relax (audited separately).
        assembly=tool('avr-gcc',*flags,'-x','assembler-with-cpp','-E',source)
        assembly=re.sub(r'(?m)^(\s*)(jmp|call)\s+([^;\n]+)',lambda m:m[1]+'.word '+('0x940c' if m[2]=='jmp' else '0x940e')+',pm('+m[3].strip()+')',assembly)
        safe=OUT/(source.stem+'-fixed.s');safe.write_text(assembly)
        tool('avr-gcc',*flags,'-x','assembler','-c',safe,'-o',obj)
    else:tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=OUT/'SFA2-walk.elf'
tool('avr-gcc','-mmcu=atmega644','-Os','-flto','-finline-limit=2','-fno-ipa-sra','-mcall-prologues',*SIZE_CFLAGS,*(['-fno-tree-loop-optimize','-fno-move-loop-invariants'] if rollback else []),'-Wl,--gc-sections,--relax','-Wl,-Map='+str(OUT/'SFA2-walk.map'),*objects,'-o',elf)
for fmt,ext in (('binary','bin'),('ihex','hex')):tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'SFA2-walk.{ext}')
if samsho4 and os.environ.get('SFA2_PLAYABLE','1')=='1':
    # Timer 1 compare A and B (vectors 13 and 14) must stay three-cycle jmps.
    image=(OUT/'SFA2-walk.bin').read_bytes()
    for vector in (13,14):
        if image[vector*4:vector*4+2]!=bytes((0x0c,0x94)):
            raise ValueError(f'Linker relaxation shortened sync interrupt vector {vector}')
(OUT/'SFA2-walk.lss').write_text(tool('avr-objdump','-d','-z',elf));symbols=re.sub(r'\.lto_priv\.\d+', '', tool('avr-nm','-n','-S',elf))
# Stable debugger entry aliases for functions folded into their sole caller.
for original,alias in [('GameStartFight','GameReset'),('audio_events_begin','AudioGameEvents')]:
    match=re.search(r'(?m)^([0-9a-f]+) (?:[0-9a-f]+ )?[Tt] '+original+r'$',symbols)
    if match and not re.search(r'(?m) '+alias+r'$',symbols):symbols+=match[1]+' T '+alias+'\n'
(OUT/'SFA2-walk.sym').write_text(symbols)
if samsho4:
    # The mixer's 512-byte aligned tables follow the vectors and the small
    # flash tables. While those fit below 0x200 the tables start there; one
    # byte more moves them to 0x400 and wastes 512 bytes of flash. Place new
    # flash data in SPI metadata, or in a .text.* section as error_font is.
    lut=re.search(r'(?m)^([0-9a-f]+) [Tt] audio_music_delta$',symbols)
    if lut and int(lut[1],16)!=0x200:
        raise ValueError(f'Mixer tables start at {lut[1]}, not 0x200: flash tables outgrew the space below them')
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0);sram=sizes.get('.data',0)+sizes.get('.bss',0)
if samsho4:
    eeprom_code = re.findall(r'(?im)^.*\s[TtWw]\s+\S*eeprom\S*$', symbols)
    if eeprom_code or sizes.get('.eeprom', 0):
        raise ValueError(f"Samurai Shodown IV links EEPROM code or data: {eeprom_code}")
if samsho4:
    permanent_bytes=sum(size for _,_,size in meta['boot_plan'])+meta['boot_directory_bytes']
    match_bytes=meta.get('samsho4_match_graphics_bytes',2*meta['samsho4_fighter_bank_bytes'])+51200+max(meta['audio_music_sizes'][:-2])+meta['samsho4_matchup_metadata_bytes']
    spi_used=permanent_bytes+match_bytes+400*assets.HEIGHT
    if meta.get('samsho4_spi_regions'):
        end=0;spi_used=0
        for address,size in sorted(meta['samsho4_spi_regions']):
            assert 0<=address<=address+size<=0x400000
            spi_used+=max(0,address+size-max(address,end))
            end=max(end,address+size)

else:
    spi_used=resident_bytes+meta.get('announcer_bytes',0)+meta.get('ui_bytes',0)+meta.get('menu_idle_bytes',0)+max(meta['audio_music_sizes'][:len(meta['fighter_registry'])])+sum(meta['audio_music_sizes'][i] for i in (18,19,21))+meta.get('boot_directory_bytes',0)+25600+400*assets.HEIGHT
memory=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,application_flash_free=61440-flash,spi_asset_bytes=resident_bytes,archive_bytes=len(pack),music_slot=meta['audio_music_slot'],max_music_bytes=max(meta['audio_music_sizes']),framebuffer_bytes=400*assets.HEIGHT,spi_used_bytes=spi_used,highest_spi_address_exclusive=0x3e0000+200*assets.HEIGHT,image_pixels_in_flash=0)
if samsho4:
    memory['highest_spi_address_exclusive']=max(memory['highest_spi_address_exclusive'],
                                                max(target+size for _,target,size in meta['boot_plan']))
    if meta.get('samsho4_spi_regions'):memory['highest_spi_address_exclusive']=max(a+n for a,n in meta['samsho4_spi_regions'])
    if meta.get('samsho4_spi_regions'):memory['spi_asset_bytes']=spi_used-400*assets.HEIGHT
    assert memory['highest_spi_address_exclusive']<=0x400000
assert flash<=61440 and sram<4096
memory.update(rollback=rollback,rollback_window=4 if rollback else 0,compiler=tool('avr-gcc','--version').splitlines()[0],network_assembly=network and os.environ.get('SFA2_ASM_NETWORK','1')=='1',network_poll_assembly=network and os.environ.get('SFA2_ASM_NETWORK','1')=='1')
memory['bus_assembly']=os.environ.get('SFA2_ASM_BUS','1')=='1'
if rollback:
    assert memory['highest_spi_address_exclusive']<=0x3f0000
    memory['rollback_snapshot_offset']=0x3f0000
    memory['highest_spi_address_exclusive']=0x3f1000
    memory['spi_used_bytes']+=4096
(OUT/'memory.json').write_text(json.dumps(memory,indent=2))
properties=OUT/'gameinfo.properties'
if (ROOT/'icon.raw').exists():(OUT/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
title,description=('Samurai Shodown IV','Haohmaru local versus prototype') if samsho4 else ('SFA2 walk + pose library','Street Fighter Alpha 2')
properties.write_text(f'name={title}\nauthor=Lee Weber(D3thAdd3r)\nyear=2026\nspiram=64\nesp8266=default\ndesc={description}\nicon=icon.raw\ndependency=WALK.DAT\n')
packrom=Path(os.environ.get('PACKROM') or str(ROOT.parents[1]/('tools/packrom/packrom.exe' if os.name=='nt' else 'tools/packrom/packrom'))).resolve()
if os.name!='nt' and not os.environ.get('PACKROM') and not os.access(packrom,os.X_OK):
    source=packrom.with_suffix('.cpp')
    packrom=OUT/'packrom'
    if not packrom.is_file() or packrom.stat().st_mtime<source.stat().st_mtime:
        subprocess.run([os.environ.get('CXX','g++'),'-O2',str(source),'-o',str(packrom)],check=True)
result=subprocess.run([str(packrom),'SFA2-walk.hex',rom_name+'.uze',properties.name],cwd=OUT,capture_output=True,text=True)
(OUT/'packrom.log').write_text(result.stdout+result.stderr)
result.check_returncode()
rom=(OUT/'SFA2-walk.bin').read_bytes();uze=(OUT/(rom_name+'.uze')).read_bytes()
assert uze[:7]==b'UZEBOX\1'
assert struct.unpack_from('<I',uze,8)[0]==len(rom)
assert uze[512:512+len(rom)]==rom
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert uze[512+len(rom):61952]==b'\xff'*(61440-len(rom))
assert struct.unpack_from('<I',uze,405)[0]==len(pack)
assert uze[61952:]==pack
(OUT/'package-checks.json').write_text(json.dumps(dict(passed=True,rom_sha256=hashlib.sha256(uze).hexdigest(),packer=str(packrom),file_bytes=len(uze),flash_bytes=len(rom),dependency_offset=61952,dependency_bytes=len(pack)),indent=2))
# Experimental builds are published only after validation.
# Remove the formerly published companion: the verified UZE now contains it.

print(json.dumps(memory,indent=2))
