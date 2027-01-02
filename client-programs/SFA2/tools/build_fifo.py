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
(OUT/"fighter_table_assets.h").write_text(f"#define FIGHTER_TABLES_OFFSET {fighter_offset}\n")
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
from export_dialogue import generate as generate_dialogue
meta=generate_dialogue(OUT,meta)
from export_voice_extension import generate as generate_voice_extension
meta=generate_voice_extension(OUT,meta)
from compact_scenes import generate as compact_scenes
meta=compact_scenes(OUT,meta)
from stage_menu_preload import generate as stage_menu_preload
meta=stage_menu_preload(OUT,meta)
from stage_story_audio import generate as stage_story_audio
meta=stage_story_audio(OUT,meta)
from fmv_resident import refresh as refresh_fmv_resident
pack,preload_report=refresh_fmv_resident((OUT/'WALK.DAT').read_bytes(),meta)
(OUT/'WALK.DAT').write_bytes(pack)
(OUT/'fmv-resident-checks.json').write_text(json.dumps(preload_report,indent=2)+'\n')
from scanout_kernel import generate as generate_kernel
generate_kernel(OUT)
def tool(name,*args):
    try:return subprocess.check_output([str(BIN/(name+('.exe' if os.name=='nt' else ''))),*map(str,args)],text=True,stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as e:print(e.output);raise
# Keep aggregate arguments intact: AVR IPA scalar replacement exceeds the flash budget.
flags=['-mmcu=atmega644','-Os','-flto','-finline-limit=2','-fno-ipa-sra','-mcall-prologues','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT='+str(assets.HEIGHT),'-DSFA2_PLAYABLE='+os.environ.get('SFA2_PLAYABLE','1'),'-DVIDEO_MODE_PATH='+str(ROOT/'fifo_display').replace('\\','/'),'-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
# The relink path also accepts an existing asset export. Verify its Bison
# bank before enabling commands that select the four new profiles.
from bison_warps import verify_archive
verify_archive(pack,json.loads((OUT/'assets.json').read_text()))
network=os.environ.get('SFA2_NET','1')=='1'
flags+=['-DSFA2_NET='+str(int(network))]
rollback=network and os.environ.get('SFA2_ROLLBACK','1')=='1'
flags+=['-DSFA2_ROLLBACK='+str(int(rollback))]
flags+=['-DSFA2_ASM_NETWORK='+os.environ.get('SFA2_ASM_NETWORK','1')]
flags+=['-DSFA2_ASM_BUS='+os.environ.get('SFA2_ASM_BUS','1')]
if rollback:flags+=['-fno-tree-loop-optimize','-fno-move-loop-invariants','-fno-tree-fre']
if network:
    net=Path(os.environ.get('UZENET_FIRMWARE',str(ROOT.parents[2]/'uzenet-master/custom-firmware')))
    flags+=['-I'+str(net/'client'),'-I'+str(net/'include')]
    # Retain the salt; hashing the complete sources/assets separates rulesets.
    from network_identity import identity
    signature=identity(ROOT,pack,full_roster=globals().get('full_roster'),height=assets.HEIGHT)
    (OUT/'network_compat.h').write_text('#define SFA2_NET_COMPAT_BYTES '+','.join(map(str,signature))+'\n')
asm_default='1' if assets.HEIGHT==128 and os.environ.get('SFA2_PLAYABLE','1')=='1' else '0'
flags+=['-DSFA2_ASM_SPAN='+os.environ.get('SFA2_ASM_SPAN',asm_default)]
flags+=['-DSFA2_ASM_ROW='+os.environ.get('SFA2_ASM_ROW',asm_default)]
flags+=['-DSFA2_PIPELINED_BG='+os.environ.get('SFA2_PIPELINED_BG',asm_default)]
full_roster=os.environ.get('SFA2_FULL_ROSTER','0')
if full_roster!='0':
    raise SystemExit('The AVR game builds the playable roster only.')
flags+=['-DSFA2_FULL_ROSTER='+full_roster]
(OUT/'build-profile.json').write_text(json.dumps(dict(full_roster=full_roster=='1',excluded=[] if full_roster=='1' else ['Gen','Rose','Sodom','Rolento']),indent=2))
flags+=['-DSPAN_BANNER_OFFSET='+re.search(r'#define BANNER_OFFSET (\d+)',(OUT/'frontend_assets.h').read_text())[1]]
from stream_diskio import generate as stream_diskio
stream_diskio(KERNEL,OUT)
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',ROOT/'fifo_display/audio.c',ROOT/'fifo_display/haptics.c',ROOT/'fifo_display/bus.c',ROOT/'fifo_display/compositor.s',ROOT/'fifo_display/combat.S',ROOT/'fifo_display/spiram.s',OUT/'pff.c',OUT/'diskio.c',ROOT/'fifo_display/main.c',ROOT/'fifo_display/game.c',ROOT/'fifo_display/fighter_tables.c',ROOT/'fifo_display/mixer/three.s']
if os.environ.get('SFA2_ASM_DISK','1')=='1':
    sources[sources.index(OUT/'diskio.c')]=ROOT/'fifo_display/sd_disk.S'
asm_loader=os.environ.get('SFA2_ASM_LOADER','1')=='1'
flags+=['-DSFA2_ASM_LOADER='+str(int(asm_loader))]
from loader_constants import generate as loader_constants
loader_constants(ROOT,OUT,assets.HEIGHT)
if asm_loader:sources += [ROOT/'fifo_display/asset_loader.S',ROOT/'fifo_display/intro_player.S',ROOT/'fifo_display/scene_loader.S']
asm_presentation=os.environ.get('SFA2_ASM_PRESENTATION','1')=='1'
flags+=['-DSFA2_ASM_PRESENTATION='+str(int(asm_presentation))]
if asm_presentation:sources.append(ROOT/'fifo_display/presentation.S')
asm_scene=os.environ.get('SFA2_ASM_SCENE',str(int(asm_presentation)))=='1'
flags+=['-DSFA2_ASM_SCENE='+str(int(asm_scene))]
if asm_scene:
    assert asm_presentation
    sources.append(ROOT/'fifo_display/scene_renderer.S')
asm_main=os.environ.get('SFA2_ASM_MAIN',str(int(asm_scene)))=='1'
flags+=['-DSFA2_ASM_MAIN='+str(int(asm_main))]
if asm_main:
    assert asm_scene and asm_presentation and asm_loader and network and rollback
    assert os.environ.get('SFA2_ASM_ROW',asm_default)=='1'
    sources.remove(ROOT/'fifo_display/main.c')
    sources += [ROOT/'fifo_display/main_state.S',ROOT/'fifo_display/main_control.S',ROOT/'fifo_display/error_display.S']
    # Validate typed C ABI assertions without linking any C main code or data.
    tool('avr-gcc',*flags,'-std=gnu99','-fsyntax-only',ROOT/'fifo_display/main.c')
asm_game_core=os.environ.get('SFA2_ASM_GAME_CORE',str(int(asm_main)))=='1'
flags+=['-DSFA2_ASM_GAME_CORE='+str(int(asm_game_core))]
if asm_game_core:
    assert asm_main and os.environ.get('SFA2_FULL_ROSTER','0')=='0'
    sources += [ROOT/'fifo_display/game_state.S',ROOT/'fifo_display/game_core.S',ROOT/'fifo_display/game_presentation.S']
asm_commands=os.environ.get('SFA2_ASM_COMMANDS',str(int(asm_game_core)))=='1'
flags+=['-DSFA2_ASM_COMMANDS='+str(int(asm_commands))]
if asm_commands:
    assert asm_game_core and os.environ.get('SFA2_ASM_SEQUENCE_DISPATCH','1')=='1'
    sources += [ROOT/'fifo_display/motion_parser.S',ROOT/'fifo_display/game_commands.S']
asm_sequence_exec=os.environ.get('SFA2_ASM_SEQUENCE_EXEC',str(int(asm_commands)))=='1'
flags+=['-DSFA2_ASM_SEQUENCE_EXEC='+str(int(asm_sequence_exec))]
if asm_sequence_exec:
    assert asm_commands and asm_game_core
    sources += [ROOT/'fifo_display/sequence_readers.S',ROOT/'fifo_display/sequence_support.S',ROOT/'fifo_display/sequence_control.S',ROOT/'fifo_display/sequence_advance.S',ROOT/'fifo_display/mechanics.S']
asm_combat_support=os.environ.get('SFA2_ASM_COMBAT_SUPPORT',str(int(asm_sequence_exec)))=='1'
flags+=['-DSFA2_ASM_COMBAT_SUPPORT='+str(int(asm_combat_support))]
if asm_combat_support:
    assert asm_sequence_exec
    sources += [ROOT/'fifo_display/combat_readers.S',ROOT/'fifo_display/combat_damage.S',ROOT/'fifo_display/combat_predicates.S',ROOT/'fifo_display/combat_shapes.S',ROOT/'fifo_display/combat_overlap.S']
asm_hit_resolution=os.environ.get('SFA2_ASM_HIT_RESOLUTION',str(int(asm_combat_support)))=='1'
flags+=['-DSFA2_ASM_HIT_RESOLUTION='+str(int(asm_hit_resolution))]
if asm_hit_resolution:
    assert asm_combat_support
    sources += [ROOT/'fifo_display/hit_physics.S',ROOT/'fifo_display/strike.S',ROOT/'fifo_display/melee.S',ROOT/'fifo_display/projectiles.S']
asm_throws=os.environ.get('SFA2_ASM_THROWS',str(int(asm_hit_resolution)))=='1'
flags+=['-DSFA2_ASM_THROWS='+str(int(asm_throws))]
if asm_throws:
    assert asm_hit_resolution
    sources += [ROOT/'fifo_display/recovery.S',ROOT/'fifo_display/throws.S',ROOT/'fifo_display/air_throws.S',ROOT/'fifo_display/game_pose.S']
asm_game_scheduler=os.environ.get('SFA2_ASM_GAME_SCHEDULER',str(int(asm_throws)))=='1'
flags+=['-DSFA2_ASM_GAME_SCHEDULER='+str(int(asm_game_scheduler))]
if asm_game_scheduler:
    assert asm_throws and asm_game_core
    sources += [ROOT/'fifo_display/game_scheduler.S']
asm_step_finish=os.environ.get('SFA2_ASM_STEP_FINISH',str(int(asm_game_scheduler)))=='1'
flags+=['-DSFA2_ASM_STEP_FINISH='+str(int(asm_step_finish))]
if asm_step_finish:
    assert asm_game_scheduler
    sources += [ROOT/'fifo_display/step_finish.S']
asm_step_prepare=os.environ.get('SFA2_ASM_STEP_PREPARE',str(int(asm_game_scheduler)))=='1'
flags+=['-DSFA2_ASM_STEP_PREPARE='+str(int(asm_step_prepare))]
if asm_step_prepare:
    assert asm_game_scheduler
    sources += [ROOT/'fifo_display/step_prepare.S']
asm_step_fighter=os.environ.get('SFA2_ASM_STEP_FIGHTER',str(int(asm_step_prepare and asm_step_finish)))=='1'
flags+=['-DSFA2_ASM_STEP_FIGHTER='+str(int(asm_step_fighter))]
if asm_step_fighter:
    assert asm_step_prepare and asm_step_finish and asm_game_scheduler
    sources += [ROOT/'fifo_display/step_fighter.S']
    sources.remove(ROOT/'fifo_display/game.c')
    # Game headers/layouts remain checked without generating runtime C.
asm_fat_file=os.environ.get('SFA2_ASM_FAT_FILE','1')=='1'
flags+=['-DSFA2_ASM_FAT_FILE='+str(int(asm_fat_file))]
if asm_fat_file:sources.append(ROOT/'fifo_display/fat_file.S')
asm_fat_mount=os.environ.get('SFA2_ASM_FAT_MOUNT',str(int(asm_fat_file)))=='1'
if asm_fat_mount:
    assert asm_fat_file
    sources.remove(OUT/'pff.c')
    sources.append(ROOT/'fifo_display/fat_mount.S')
asm_sequence_dispatch=os.environ.get('SFA2_ASM_SEQUENCE_DISPATCH','1')=='1'
flags+=['-DSFA2_ASM_SEQUENCE_DISPATCH='+str(int(asm_sequence_dispatch))]
if asm_sequence_dispatch:sources.append(ROOT/'fifo_display/command_dispatch.S')
# SFA2 owns its minimal assembly kernel. Keep the previous generic build
# available as an independent behavior/timing oracle during conversion.
custom_kernel=os.environ.get('SFA2_CUSTOM_KERNEL','1')=='1'
asm_audio=os.environ.get('SFA2_ASM_AUDIO','1')=='1'
flags+=['-DSFA2_ASM_AUDIO='+str(int(asm_audio))]
if asm_audio:sources.append(ROOT/'fifo_display/audio_stream.S')
asm_audio_events=os.environ.get('SFA2_ASM_AUDIO_EVENTS',str(int(asm_audio)))=='1'
if asm_audio_events:
    assert asm_audio
    sources[sources.index(ROOT/'fifo_display/audio.c')]=ROOT/'fifo_display/audio_events.S'
# Typed C asset literals become plain assembler constants, from one source.
asm_values={}
for header in ('audio_assets.h','archive_assets.h','presentation_assets.h'):
    for name,value in re.findall(r'(?m)^#define (AUDIO_DIRECTORY_SLOT|AUDIO_DESCRIPTOR_OFFSET|AUDIO_SEGMENT_COUNT|AUDIO_SFX_COUNT|AUDIO_VOICE_OFFSET|AUDIO_SEQUENCE_CUES_OFFSET|PRESENTATION_DIRECT_VOICES|ANNOUNCER_[A-Z0-9_]+|MISC_[A-Z0-9_]+) (0x[0-9a-fA-F]+|[0-9]+)(?:UL|U|L)?$',(OUT/header).read_text()):asm_values[name]=int(value,0)
assert all(name in asm_values for name in ('AUDIO_DIRECTORY_SLOT','AUDIO_DESCRIPTOR_OFFSET','AUDIO_SEGMENT_COUNT','AUDIO_SFX_COUNT','AUDIO_VOICE_OFFSET'))
(OUT/'audio_runtime.inc').write_text(''.join('#define ASM_'+name+' '+str(value)+'\n' for name,value in sorted(asm_values.items())))
if custom_kernel:
    sources[:3]=[ROOT/'fifo_display/kernel/timing.S',ROOT/'fifo_display/kernel/startup.S',ROOT/'fifo_display/kernel/controllers.S']
    sources[sources.index(ROOT/'fifo_display/haptics.c')]=ROOT/'fifo_display/haptics.S'
    sources[sources.index(ROOT/'fifo_display/fighter_tables.c')]=ROOT/'fifo_display/fighter_tables.S'
    if os.environ.get('SFA2_ASM_BUS','1')=='1':sources.remove(ROOT/'fifo_display/bus.c')
else:
    # Start Timer1 after initialization. The first compare
    # must arrive after interrupts are enabled, within the sync jitter window.
    core=(KERNEL/'uzeboxCore.c').read_text()
    core,count=re.subn(r'(?m)^\tio_set\(TCCR1B,\(1<<WGM12\)\+\(1<<CS10\)\),[^\n]*\n\tio_set\(TIMSK1,\(1<<OCIE1A\)\),[^\n]*$', '\tio_set(TIMSK1,0),',core)
    assert count==1
    # AVR reset already clears I. Disable any inherited watchdog before Timer1.
    core=core.replace('\tcli();\n','',1)
    assert core.count('    wdt_disable();')==1
    core=core.replace('    wdt_disable();', """    __asm__ volatile("wdr\\n\\tsts %0,%1\\n\\tsts %0,__zero_reg__"
            :: "n" (_SFR_MEM_ADDR(WDTCSR)), "r" ((u8)((1<<WDCE)|(1<<WDE))) : "memory");""")
    startup='\tInitializeVideoMode();\n\n\tsei();'
    assert core.count(startup)==1
    core=core.replace(startup, '\tInitializeVideoMode();\n\tTIFR1=(1<<OCF1A)|(1<<OCF1B);\n\tTIMSK1=(1<<OCIE1A);\n\tTCCR1B=(1<<WGM12)|(1<<CS10);\n\tsei();')
    (OUT/'uzeboxCore.c').write_text(core)
    sources[1]=OUT/'uzeboxCore.c'

    kernel=(KERNEL/'uzeboxVideoEngineCore.s').read_text()
    # The smaller image lets the linker relax both Timer1 vectors to RJMP.
    # Restore the cycle expected by the counter-based latency compensation.
    for vector in ('TIMER1_COMPA_vect:', 'TIMER1_COMPB_vect:'):
        assert kernel.count(vector)==1
        kernel=kernel.replace(vector, vector+'\n\tnop')
    # A reset request is armed at the end of the last HSYNC, before SEI.
    # The normal video interrupts continue until the watchdog resets the MCU.
    reset_start=kernel.index('SoftReset:\n')
    reset_end=kernel.index('.section .text.WaitUs',reset_start)
    kernel=kernel[:reset_start]+"""SoftReset:
        ldi r24,1
        sts sfa_reset_requested,r24
        ret

    .pushsection .bss
    sfa_reset_requested: .space 1
    .popsection

    """+kernel[reset_end:]
    slot='\tsei ;must enable ints for re-entrant sync pulses'
    assert kernel.count(slot)==1
    kernel=kernel.replace(slot,"""    lds ZL,sfa_reset_requested
        tst ZL
        breq .Lsfa_reset_done
        clr ZH
        sts sfa_reset_requested,ZH
        lds ZL,_SFR_MEM_ADDR(WDTCSR)
        sbrc ZL,WDE
        rjmp .Lsfa_reset_done
        ldi ZL,(1<<WDCE)|(1<<WDE)
        ldi ZH,(1<<WDE)
        wdr
        sts _SFR_MEM_ADDR(WDTCSR),ZL
        sts _SFR_MEM_ADDR(WDTCSR),ZH
    .Lsfa_reset_done:
    """+slot)
    if os.environ.get('SFA2_PLAYABLE','1')=='1':
        kernel,count=re.subn(r'(?m)^\tlds ZL,post_vsync_user_callback\+0\n(?:[^\n]*\n)*?\ticall$',r'\tcall CaptureInput',kernel)
        assert count==1
    # Re-read the high byte around the low byte. The ISR completes the
    # counter update before foreground resumes, so rollover just retries.
    clock='GetVsyncCounter:\n\tlds r24,vsync_counter\n\tlds r25,vsync_counter+1'
    assert kernel.count(clock)==1
    kernel=kernel.replace(clock,'GetVsyncCounter:\n\tlds r25,vsync_counter+1\n\tlds r24,vsync_counter\n\tlds r0,vsync_counter+1\n\tcp r0,r25\n\tbrne GetVsyncCounter')
    # The outer VSYNC handler has enabled nested interrupts. Keep I set while
    # restoring the saved flags, and bypass the direct COMPA UART slot.
    exit_code='sync_end:\t\n\t;restore flags\n\tpop ZL\n\tout _SFR_IO_ADDR(SREG),ZL'
    assert kernel.count(exit_code)==1
    uart_slot='\n\tcall NetworkUartBlank' if network else ''
    kernel=kernel.replace(exit_code, '\tpop ZL\n\tori ZL,0x80\n\trjmp .Lsfa_sync_flags\nsync_end:'+uart_slot+'\n\tpop ZL\n.Lsfa_sync_flags:\n\tout _SFR_IO_ADDR(SREG),ZL')
    (OUT/'uzeboxVideoEngineCore.s').write_text(kernel)
    sources[0]=OUT/'uzeboxVideoEngineCore.s'
if network:
    # Entry timeout and malformed entry records can fault after RX is enabled.
    # Publish the phase only. The video ISR releases PA7 and READY.
    transport=(net/'client/un_minimal_avr.S').read_text()
    for target in ('    rjmp .Lfault\n1:  cpi r18,3', '.Lentry_fault:\n    rjmp .Lfault'):
        assert transport.count(target)==1
        transport=transport.replace(target,target.replace('rjmp .Lfault','rjmp .Lsfa_entry_fault'))
    transport+='\n.Lsfa_entry_fault:\n    ldi r24,7\n    std Z+PHASE,r24\n    clr r24\n    ret\n'
    (OUT/'un_minimal_avr.S').write_text(transport)
    sources += [ROOT/'fifo_display/network.c',ROOT/'fifo_display/network_core.S',net/'client/un_uart_avr.c',
                OUT/'un_minimal_avr.S',*([ROOT/'fifo_display/transport_uart.S'] if custom_kernel else [])]
    if custom_kernel:sources.remove(net/'client/un_uart_avr.c')
    if os.environ.get('SFA2_ASM_NET_SESSION',os.environ.get('SFA2_ASM_NETWORK','1'))=='1':
        assert os.environ.get('SFA2_ASM_NETWORK','1')=='1'
        sources[sources.index(ROOT/'fifo_display/network.c')]=ROOT/'fifo_display/network_session.S'
if asm_step_fighter:tool('avr-gcc',*flags,'-std=gnu99','-fsyntax-only',ROOT/'fifo_display/game.c')
objects=[]
sources += [ROOT/'fifo_display/bus.S',ROOT/'fifo_display/interrupts.S']
runtime_C=any(p.suffix.lower()!='.s'for p in sources)
compile_checks=[]
if asm_main:compile_checks.append(dict(path=str(ROOT/'fifo_display/main.c'),purpose='typed ABI assertions; -fsyntax-only, no runtime object'))
if asm_step_fighter:compile_checks.append(dict(path=str(ROOT/'fifo_display/game.c'),purpose='typed game ABI assertions; -fsyntax-only, no runtime object'))
(OUT/'build-sources.json').write_text(json.dumps(dict(custom_kernel=custom_kernel,entire_runtime_assembly=not runtime_C,inputs=[dict(path=str(p),language='assembly'if p.suffix.lower()=='.s'else'C')for p in sources],compile_only_C_checks=compile_checks),indent=2))
for source in sources:
    obj=OUT/(source.stem+('-asm' if source.name=='bus.S' else '')+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    # AVR forward propagation inflates this large state machine (~1.2 KiB).
    if source.name=='game.c':extra+=['-fno-tree-forwprop']
    if source.suffix.lower()=='.s' and source.name not in ('combat.S','network_core.S','network_session.S','sd_disk.S','fat_file.S','fat_mount.S','asset_loader.S','intro_player.S','presentation.S','scene_renderer.S','main_control.S','error_display.S','game_core.S','game_presentation.S','motion_parser.S','game_commands.S','sequence_readers.S','sequence_support.S','sequence_control.S','sequence_advance.S','combat_readers.S','combat_damage.S','combat_predicates.S','combat_shapes.S','combat_overlap.S','hit_physics.S','strike.S','melee.S','projectiles.S','recovery.S','throws.S','game_pose.S','game_scheduler.S','step_finish.S','step_prepare.S','step_fighter.S','mechanics.S','air_throws.S','audio_events.S','audio_stream.S','scene_loader.S','command_dispatch.S','bus.S','interrupts.S'):
        # Preserve scanout/mixer/SPI call widths while shortening C calls.
        # The labelled foreground RowCore call can relax (audited separately).
        assembly=tool('avr-gcc',*flags,'-x','assembler-with-cpp','-E',source)
        assembly=re.sub(r'(?m)^(\s*)(jmp|call)\s+([^;\n]+)',lambda m:m[1]+'.word '+('0x940c' if m[2]=='jmp' else '0x940e')+',pm('+m[3].strip()+')',assembly)
        safe=OUT/(source.stem+'-fixed.s');safe.write_text(assembly)
        tool('avr-gcc',*flags,'-x','assembler','-c',safe,'-o',obj)
    else:tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
    if source.name=='three.s':
        # The final plane has a separate byte-aligned input section. Preserve
        # object relocations in the unused aux-delta tail's foreground code.
        table=OUT/'mixer-tables.bin'
        tool('avr-objcopy','--dump-section','.progmem.data='+str(table),obj)
        raw=table.read_bytes();assert len(raw)==1024
        tail=OUT/'mixer-aux-tail.bin'
        tool('avr-objcopy','--dump-section','.progmem.sfa_aux_tail='+str(tail),obj)
        assert len(tail.read_bytes())==360
        table.write_bytes(raw+tail.read_bytes())

elf=OUT/'SFA2-walk.elf'
tool('avr-gcc','-mmcu=atmega644','-Os','-flto','-finline-limit=2','-fno-ipa-sra','-mcall-prologues',*(['-fno-tree-loop-optimize','-fno-move-loop-invariants','-fno-tree-fre'] if rollback else []),'-Wl,--gc-sections,--relax',*(['-Wl,-u,audio_aux_next'] if custom_kernel else []),*(['-Wl,-u,SfaStackGrow,-u,SfaStackShrink']if runtime_C else []),'-Wl,-Map='+str(OUT/'SFA2-walk.map'),*objects,'-o',elf)
# AVR code addresses are words. Functions sharing .progmem padding must
# request word alignment too; PM relocations can silently truncate odd ones.
function_symbols=[(int(fields[1],16),fields[-1]) for line in tool('avr-readelf','-s','-W',elf).splitlines() if len(fields:=line.split())>=8 and fields[3]=='FUNC' and fields[6]!='UND']
assert function_symbols and all(address%2==0 for address,name in function_symbols),[(name,hex(address))for address,name in function_symbols if address%2]
(OUT/'link-layout-checks.json').write_text(json.dumps(dict(passed=True,function_count=len(function_symbols),all_function_addresses_word_aligned=True),indent=2)+'\n')
from interrupt_safe_avr import rewrite_stack_commits
if runtime_C:rewrite_stack_commits(tool,elf,OUT)
else:
    # Every live frame is now hand-written PUSH/POP. No compiler SP commits
    # or shared prologue continuations should exist, and no rewrite is used.
    assert not re.search(r'\b(?:__prologue_saves__|__epilogue_restores__|SfaStackGrow|SfaStackShrink)\b',tool('avr-nm',elf))
    assert not re.search(r'\s(?:cli|bclr\s+7)\s*(?:;[^\n]*)?$',tool('avr-objdump','-d',elf),re.M)
for fmt,ext in (('binary','bin'),('ihex','hex')):tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'SFA2-walk.{ext}')
(OUT/'SFA2-walk.lss').write_text(tool('avr-objdump','-d','-z',elf));symbols=re.sub(r'\.lto_priv\.\d+', '', tool('avr-nm','-n','-S',elf))
# Stable debugger entry aliases for functions folded into their sole caller.
for original,alias in [('GameStartFight','GameReset'),('audio_events_begin','AudioGameEvents')]:
    match=re.search(r'(?m)^([0-9a-f]+) (?:[0-9a-f]+ )?[Tt] '+original+r'$',symbols)
    if match and not re.search(r'(?m) '+alias+r'$',symbols):symbols+=match[1]+' T '+alias+'\n'
# Named debugger addresses for the compact round-reset structure.
tracker=re.search(r'(?m)^([0-9a-f]+) [0-9a-f]+ [bB] round_trackers$',symbols)
if tracker:
    base=int(tracker[1],16)
    for name,offset in dict(command_motion=0,sequence_age_high=12,sequence_air_bias=14,roll_motion=16,roll_buffer=20,super_motion=22,sequence_move=30,sequence_action=32,super_frame=38,shot_wait=48,shot_super=50,ko_slow=51,ko_divider=52,cpu_due=53,shot_released=54,round_timeout=55).items():
        if not re.search(r'(?m) '+name+r'$',symbols):symbols+=f'{base+offset:08x} b {name}\n'
(OUT/'SFA2-walk.sym').write_text(symbols)
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0);sram=sizes.get('.data',0)+sizes.get('.bss',0)
memory=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,application_flash_free=61440-flash,spi_asset_bytes=resident_bytes,archive_bytes=len(pack),music_slot=meta['audio_music_slot'],max_music_bytes=max(meta['audio_music_sizes']),framebuffer_bytes=400*assets.HEIGHT,spi_used_bytes=resident_bytes+meta.get('announcer_bytes',0)+meta.get('ui_bytes',0)+meta.get('menu_idle_bytes',0)+max(meta['audio_music_sizes'][:len(meta['fighter_registry'])])+sum(meta['audio_music_sizes'][i] for i in (18,19,21))+meta.get('boot_directory_bytes',0)+25600+400*assets.HEIGHT,highest_spi_address_exclusive=0x3e0000+200*assets.HEIGHT,image_pixels_in_flash=0)
logic_only=bool(globals().get('logic_only',False))
assert flash<=(65536 if logic_only else 61440) and sram<4096
memory.update(rollback=rollback,rollback_window=4 if rollback else 0,compiler=tool('avr-gcc','--version').splitlines()[0],network_assembly=network and os.environ.get('SFA2_ASM_NETWORK','1')=='1',network_poll_assembly=network and os.environ.get('SFA2_ASM_NETWORK','1')=='1')
memory['bus_assembly']=os.environ.get('SFA2_ASM_BUS','1')=='1'
if rollback:
    assert memory['highest_spi_address_exclusive']<=0x3f0000
    memory['rollback_snapshot_offset']=0x3f0000
    memory['highest_spi_address_exclusive']=0x3f1000
    memory['spi_used_bytes']+=4096
if 'voice_extension' in meta:
    for bank in meta['voice_extension']['banks']:
        assert bank['slot']+bank['bytes']<=0x400000
        assert bank['slot']+bank['bytes']<=0x3f0000 or bank['slot']>=0x3f1000
        memory['spi_used_bytes']+=bank['bytes']
        memory['highest_spi_address_exclusive']=max(memory['highest_spi_address_exclusive'],bank['slot']+bank['bytes'])
    memory['recovered_voice_clips']=meta['voice_extension']['clips']
if 'scene_storage' in meta:memory['spi_used_bytes']+=meta['scene_storage']['directory_bytes']
memory['logic_only']=logic_only
memory['distributable']=not logic_only
(OUT/'memory.json').write_text(json.dumps(memory,indent=2))
(OUT/'SFA2.DAT').write_bytes(pack)
if logic_only:
    assert(OUT/'UNPACKAGEABLE-CPU-FIXTURE.txt').exists()
    assert not(OUT/'SFA2.uze').exists()
    print(json.dumps(memory,indent=2))
    raise SystemExit(0)
properties=OUT/'gameinfo.properties'
if (ROOT/'icon.raw').exists():(OUT/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
properties.write_text('name=Street Fighter Alpha 2\nauthor=Lee Weber(D3thAdd3r)\nyear=2026\nspiram=64\nesp8266=default\ndesc=Street Fighter Alpha 2\nicon=icon.raw\ndependency=SFA2.DAT\n')
packrom=Path(os.environ.get('PACKROM') or str(ROOT.parents[1]/('tools/packrom/packrom.exe' if os.name=='nt' else 'tools/packrom/packrom')))
result=subprocess.run([str(packrom),'SFA2-walk.hex','SFA2.uze',properties.name],cwd=OUT,capture_output=True,text=True)
(OUT/'packrom.log').write_text(result.stdout+result.stderr)
result.check_returncode()
rom=(OUT/'SFA2-walk.bin').read_bytes();uze=(OUT/'SFA2.uze').read_bytes()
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
