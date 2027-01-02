"""Build the supported-roster port using ../MortalKombat's renderer and assets."""
import argparse,hashlib,json,os,re,struct,subprocess,zlib,shutil
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def source_fingerprints():
    files=[p for p in (ROOT/'actor_video').rglob('*') if p.is_file()]
    files += [p for p in (ROOT/'tools').glob('*.py') if not p.name.startswith(('check_','test_'))]
    files += [p for p in (ROOT/'tools/reference').rglob('*') if p.is_file() and p.suffix in ('.c','.h')]
    files.append(ROOT/'build/reference/umk3/assets/Ultimate MK3 Logo:Layered')
    return {str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(files)}
build_sources=source_fingerprints()
OUT=ROOT/'build/actors'
OUT.mkdir(parents=True,exist_ok=True)
BASE=ROOT.parent/'MortalKombat/build/actors'
SDK=ROOT.parents[1]
KERNEL=SDK/'kernel'
EXE='.exe' if os.name=='nt' else ''
bundled=ROOT/'build/toolchains/avr8-gnu-toolchain-linux_x86_64/bin'
default_bin=bundled if bundled.exists() else Path('/usr/bin' if not EXE else 'C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
BIN=Path(os.environ.get('AVR_BIN',str(default_bin)))
parser=argparse.ArgumentParser()
parser.add_argument('--assets-only',action='store_true',help='Export the embedded asset banks without compiling or installing a ROM')
parser.add_argument('--reuse-assets',action='store_true',help='Recompile runtime using the existing exported asset bank (default rebuilds all assets)')
parser.add_argument('--network',action='store_true',help='Build the Uzenet ROM UMK3NET.UZE in build/net (reuses the exported assets; no CPU opponent or pause)')
parser.add_argument('--build-dir',type=Path,default=OUT,help='Use an isolated asset/runtime directory for candidate builds')
parser.add_argument('--no-install',action='store_true',help='Keep the packaged candidate in its build directory without replacing default/')
options=parser.parse_args()
assert not options.assets_only or not (options.reuse_assets or options.network), '--assets-only requires a fresh ordinary asset export'
OUT=options.build_dir.resolve();OUT.mkdir(parents=True,exist_ok=True)
if options.network:options.reuse_assets=True
options.with_intro=False
if options.reuse_assets:
    pack=(OUT/'UMK3.ALL').read_bytes()
else:
    # Reuse the existing exported gameplay tables, audio, worlds and HUD verbatim.
    for p in BASE.glob('*.h'):shutil.copy2(p,OUT/p.name)
    shutil.copy2(BASE/'AUDIO.DAT',OUT/'AUDIO.DAT')
    # MK's boss pack is not carried: this roster has no bosses (bosses.inc).
    for name,constant,size in [('front_assets.h','MK_FRONT_BYTES',10496),('fatality_assets.h','MK_FATALITY_BYTES',0),('boss_assets.h','MK_BOSS_BYTES',0)]:
        p=OUT/name
        p.write_text(re.sub(r'#define '+constant+r' \d+UL',f'#define {constant} {size}UL',p.read_text()))
    import export_psx,export_psx_world,export_psx_audio
    for exporter in (export_psx,export_psx_world,export_psx_audio):
        exporter.OUT=OUT;exporter.main()
        if exporter is export_psx_world:
            # Arena export appends resident layer rows to MK.DAT. Keep every
            # existing offset fixed by placing AI data after those rows.
            from source_cpu_program import append_to_bank
            append_to_bank(OUT)
    (OUT/'FATAL.DAT').write_bytes(b'')
    combat=(OUT/'MK.DAT').read_bytes();frontend=(OUT/'FRONT.DAT').read_bytes()
    audio=(OUT/'AUDIO.DAT').read_bytes();world=(OUT/'WORLD.DAT').read_bytes()
    pack=combat+frontend+audio+world
    (OUT/'UMK3.ALL').write_bytes(pack)
# Reusing pre-conversion banks would change speech/music pitch even though
# the mixer itself runs at the corrected line rate. Reject those banks.
from export_psx_audio import RATE as AUDIO_RATE
audio_clock=json.loads((OUT/'audio.json').read_text())
assert audio_clock['sample_rate']==AUDIO_RATE and all(c.get('sample_rate')==AUDIO_RATE for c in audio_clock['clips'] if c['bytes']), 'Audio banks use an old sample rate; rebuild without --reuse-assets'
if options.assets_only:
    assert source_fingerprints()==build_sources,'Source changed during asset export'
    print(json.dumps(dict(assets_only=True,payload_bytes=len(pack),payload_sha256=hashlib.sha256(pack).hexdigest(),packaged=False)))
    raise SystemExit(0)
# One pixel pair is 18 cycles: 9 per DAC write, with an SPI byte collected and
# the next one started at a fixed phase. Three idle cycles after the left pixel
# are exactly dec+brne, so the line loops without moving any I/O instruction.
# r24 is free here: walk_line reloads it before every ijmp.
left=['mov ZL,r10','swap ZL','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16']
right=['mov ZL,r10','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16']
fetch=['in r10,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r2']
code=['walk_kernel_0:','ldi ZH,hi8(walk_palette)',*left,'ldi r24,78','nop','nop',
    'walk_pixel_pair:',*right,*fetch,*left,'dec r24','brne walk_pixel_pair','nop',
    # The last two pairs must not start another SPI transfer.
    *right,fetch[0],'nop',*left,'nop','nop','nop',*right,'nop','nop','jmp walk_end']
(OUT/'kernels.inc').write_text('\n'.join(code)+'\n')
def tool(name,*args):
    r=subprocess.run([str(BIN/(name+EXE)),*map(str,args)],capture_output=True,text=True)
    if r.returncode:
        raise RuntimeError(r.stdout+r.stderr)
    return r.stdout

flags=['-mcall-prologues','-flto','-mmcu=atmega644','-Os','-Werror=overflow','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT=128','-DVIDEO_MODE_PATH='+str(ROOT/'actor_video').replace('\\','/'),'-DINTRO_LOGO=0','-DNO_EEPROM_FORMAT=1','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=62','-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
from stream_diskio import generate
flags.append('-DMK_SKIP_INTRO='+str(int(not options.with_intro)))
# The network ROM is a separate build: no CPU opponent or pause, Uzenet
# lockstep instead. Both share the exported asset bank in build/actors.
NAME='UMK3NET' if options.network else 'UMK3'
DEST=(ROOT/'build/net' if OUT==ROOT/'build/actors' else OUT/'net') if options.network else OUT
DEST.mkdir(parents=True,exist_ok=True)
flags.append('-DMK_NETWORK='+str(int(options.network)))
if options.network:flags.insert(-1,'-I'+str(DEST))
generate(KERNEL,DEST,NAME.ljust(8)+'UZE')
assert f'BYTE sp[12]="{NAME.ljust(8)}UZE"' in (DEST/'pff.c').read_text(), 'Loader must open its own ROM file'
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',ROOT/'actor_video/mixer/three.s',KERNEL/'spiram.s',DEST/'pff.c',DEST/'diskio.c',ROOT/'actor_video/main.c']
if options.network:
    # Uzenet UART v4 client from the uzenet-main tree (MortalKombat's port).
    FIRMWARE=Path(os.environ.get('UZENET_FIRMWARE',str(ROOT.parents[2]/'uzenet-main-mk-20261218/custom-firmware')))
    flags+=['-I'+str(FIRMWARE/'client'),'-I'+str(FIRMWARE/'include')]
    # Both consoles must run identical rules and assets: START carries this.
    digest=hashlib.sha256(b'UMK3 lockstep 1')
    for path in sorted((ROOT/'actor_video').rglob('*')):
        if path.is_file():digest.update(path.name.encode()+b'\0'+path.read_bytes())
    digest.update(pack)
    (DEST/'network_compat.h').write_text('#define MK_NET_COMPAT_BYTES '+','.join(map(str,digest.digest()[:4]))+'\n')
    # Blank-time UART service: the outer VSYNC handler falls through to sync_end.
    kernel=(KERNEL/'uzeboxVideoEngineCore.s').read_text()
    assert kernel.count('sync_end:')==1
    kernel=kernel.replace('sync_end:','\trjmp .Lmk_sync_restore\nsync_end:\n\tcall NetworkUartBlank\n.Lmk_sync_restore:')
    (DEST/'uzeboxVideoEngineCore.s').write_text(kernel);sources[0]=DEST/'uzeboxVideoEngineCore.s'
    # A parser fault while video owns the UART publishes PHASE only; the
    # video service then releases PA7 (as in MortalKombat's build).
    minimal=(FIRMWARE/'client/un_minimal_avr.S').read_text()
    fault='    std Z+PHASE,r24\n    std Z+READY,r1\n    clr r24'
    assert minimal.count(fault)==1
    minimal=minimal.replace(fault,'    std Z+PHASE,r24\n    clr r24\n'
        '    lds r18,_SFR_MEM_ADDR(UCSR0B)\n    sbrc r18,RXEN0\n    rjmp .Lreturn\n    std Z+READY,r1')
    # Its functions branch into each other's sections: keep them in one, so
    # function placement cannot separate them.
    # Lockstep uses neither snapshots nor datagrams; drop them so the short
    # branches between the remaining functions stay in range.
    parts=re.split(r'(?=\.section \.text\.\w+,"ax",@progbits)',minimal)
    minimal=''.join(q for q in parts if not re.match(r'\.section \.text\.um_(snapshot|datagram),',q))
    minimal=re.sub(r'\.section \.text\.\w+,"ax",@progbits','.section .text.un_minimal,"ax",@progbits',minimal)
    (DEST/'un_minimal_avr.S').write_text(minimal);sources.append(DEST/'un_minimal_avr.S')
from fixed_asm import protect as protect_asm,guard as guard_asm,verify as verify_asm
sources.append(ROOT/'tools/reference/cpu_random_avr.S')
objects=[];fixed_objects=[]
# C-only size options; handwritten assembly retains every instruction slot.
cflags=['-std=gnu99','-fno-move-loop-invariants','-finline-limit=0','-fno-tree-loop-optimize','-fno-reorder-blocks',
    '-mstrict-X','-fno-tree-bit-ccp','-fira-region=all','-fno-store-merging',
    '-fno-tree-dominator-opts','-fno-tree-loop-im','-fno-tree-tail-merge','-fno-jump-tables','-fno-inline-small-functions','-fipa-pta','-fno-guess-branch-probability']
native_extra_flags=json.loads(os.environ.get('MK_NATIVE_SIZE_CFLAGS','[]' if options.network else '["-flto-partition=one"]'))
native_link_cflags=cflags[-7:]+native_extra_flags
cflags+=native_extra_flags
for source in sources:
    obj=DEST/(source.stem+'.o');objects.append(obj)
    if source.name=='un_minimal_avr.S':tool('avr-gcc',*flags,'-c',source,'-o',obj) # not cycle-timed
    elif source.suffix.lower()=='.s':
        text=tool('avr-gcc',*flags,'-E','-P','-x','assembler-with-cpp',source)
        text,count=protect_asm(text)
        fixed=DEST/('fixed-'+source.stem+'.s');fixed.write_text(text)
        tool('avr-gcc',*flags,'-x','assembler','-c',fixed,'-o',obj)
        guard_asm(tool,obj,source.stem);fixed_objects.append((obj,source.stem))
    else:tool('avr-gcc',*flags,*cflags,'-c',source,'-o',obj)
elf=DEST/'MK.elf'
# Stable debugger aliases for scratch shared between simulation and rendering.
scratch_symbols={'music_pos':('mk_music_cursor',0),'music_left':('mk_music_cursor',3),'mk_ice_keys':('walk_cache',114),'mk_hurt_box':('mk_row_scratch',0),'mk_attack_box':('mk_row_scratch',16),
    'mk_collision_frame':('mk_row_scratch',32),'mk_collision_root':('mk_row_scratch',36),
    'mk_attack_root':('mk_row_scratch',44),'native_velocity':('mk_row_scratch',52),
    'native_applied':('mk_row_scratch',52),'mk_normal_rule':('mk_row_scratch',60),'react_rule':('walk_cache',228),
    'mk_clone_stamp':('walk_cache',130),'mk_motion_third_age':('walk_cache',122),'mk_special_kind':('walk_cache',128),'mk_blood_age':('mk_blood_state',0),'mk_blood_heavy':('mk_blood_state',2),'mk_blood_flip':('mk_blood_state',4),'mk_blood_x':('mk_blood_state',6),'mk_blood_y':('mk_blood_state',10),'react_origin':('walk_cache',244),'prop_fraction':('walk_cache',252)}
aliases=[f'-Wl,--defsym={name}={base}+{offset}' for name,(base,offset) in scratch_symbols.items()]
link=['-mcall-prologues','-flto','-mmcu=atmega644','-Wl,--gc-sections','-fdata-sections',*native_link_cflags]
# Function placement: link once with a section per function, then order the
# sections so more calls relax to RCALL/RJMP (tools/link_order.py).
import link_order
# Non-executable layout probes may exceed device capacity before placement.
# The ordered relaxed link below still uses the physical ATmega644 region;
# the production application assertion remains 61440 bytes.
layout=DEST/'MK.layout.elf' 
tool('avr-gcc',*link,'-Wl,--defsym=__TEXT_REGION_LENGTH__=131072','-ffunction-sections','-Wl,--relax','-Wl,-Map='+str(DEST/'MK.layout.map'),*aliases,*objects,'-o',layout)
default_script=re.search(r'^={20,}\n(.*?)^={20,}',tool('avr-gcc','-mmcu=atmega644','-Wl,--relax','-Wl,--verbose',*link,'-Wl,--defsym=__TEXT_REGION_LENGTH__=131072',*aliases,*objects,'-o',DEST/'MK.verbose.elf'),re.M|re.S).group(1)
# The search lands in a different local best for each seed, a few dozen
# bytes apart once linked, so several seeds run side by side and the smallest
# relaxed link wins (the lowest seed on a tie): the result depends only on
# the code. Search 32 seeds to fit the native forming-object renderer.
from concurrent.futures import ProcessPoolExecutor,ThreadPoolExecutor
layout_map=(DEST/'MK.layout.map').read_text();layout_code=tool('avr-objdump','-d','--no-show-raw-insn',layout)
# MK_LINK_SEEDS=1,2,...,8 tries more seeds when hunting the last few bytes.
seeds=tuple(int(s) for s in os.environ.get('MK_LINK_SEEDS',','.join(map(str,range(1,33)))).split(','))
with ProcessPoolExecutor(len(seeds)) as pool:orders=list(pool.map(link_order.order,[layout_map]*len(seeds),[layout_code]*len(seeds),seeds))
before,padding,padding_linked=link_order.pack(layout_map)
def trial(seed,placed):
    script=DEST/f'MK.seed{seed}.x';script.write_text(link_order.place_progmem(link_order.script(default_script,placed),before))
    out=DEST/f'MK.seed{seed}.elf'
    tool('avr-gcc',*link,'-ffunction-sections','-Wl,-T,'+str(script),'-Wl,--relax',*aliases,*objects,'-o',out)
    size={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',out),re.M)}
    out.unlink();return size.get('.text',0)+size.get('.data',0)
with ThreadPoolExecutor(len(seeds)) as pool:trials=list(pool.map(trial,seeds,[o[0] for o in orders]))
best=min(range(len(seeds)),key=lambda k:(trials[k],seeds[k]))
placed,placement=orders[best]
placement.update(seed_flash={str(s):t for s,t in zip(seeds,trials)},progmem_padding=padding,progmem_padding_unpacked=padding_linked,progmem_before_mixer=len(before))
(DEST/f'MK.seed{seeds[best]}.x').replace(DEST/'MK.x')
for s in seeds:(DEST/f'MK.seed{s}.x').unlink(missing_ok=True)
link+=['-ffunction-sections','-Wl,-T,'+str(DEST/'MK.x')]
plain=DEST/'MK.unrelaxed.elf'
# This ELF is only the assembly verifier's pre-relaxation reference. Its
# unshortened C calls may exceed the device's byte capacity even when the
# relaxed program fits. It is never executed or packaged. Keep the actual
# device link and the 61440-byte application-size assertion below unchanged.
tool('avr-gcc',*link,'-Wl,--defsym=__TEXT_REGION_LENGTH__=131072',*aliases,*objects,'-o',plain)
tool('avr-gcc',*link,'-Wl,--relax','-Wl,-Map='+str(DEST/'MK.map'),*aliases,*objects,'-o',elf)
assembly_guard=verify_asm(fixed_objects,plain,elf)
for fmt,ext in [('binary','bin'),('ihex','hex')]:
    tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,DEST/f'MK.{ext}')
(DEST/'MK.sym').write_text(tool('avr-nm','-n','-S',elf))
(DEST/'MK.lss').write_text(tool('avr-objdump','-d','-z',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0)
sram=sizes.get('.data',0)+sizes.get('.bss',0)
assert flash<=61440 and sram<4096,('flash',flash,'sram',sram)
assert source_fingerprints()==build_sources,'Runtime/exporter source changed during this build; rebuild before packaging'
(DEST/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
(DEST/'gameinfo.properties').write_text('name=UMK3 '+('Uzenet' if options.network else 'Uzebox')+' development\nauthor=Uzebox port\nyear=2026\nspiram=64\nicon=icon.raw\ndependency=UMK3.ALL\n')
if options.network and not (DEST/'UMK3.ALL').exists():(DEST/'UMK3.ALL').symlink_to(OUT/'UMK3.ALL')
r=subprocess.run([str(ROOT.parents[1]/('tools/packrom/packrom'+EXE)),'MK.hex',NAME+'.UZE','gameinfo.properties'],cwd=DEST,capture_output=True,text=True)
(DEST/'packrom.log').write_text(r.stdout+r.stderr);r.check_returncode()
rom=(DEST/'MK.bin').read_bytes();uze=(DEST/(NAME+'.UZE')).read_bytes()
assert uze[:7]==b'UZEBOX\1' and uze[512:512+len(rom)]==rom
assert uze[512+len(rom):61952]==b'\xff'*(61440-len(rom))
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert struct.unpack_from('<I',uze,405)[0]==len(pack) and uze[61952:]==pack


assembly_guard['uze_sha256']=hashlib.sha256(uze).hexdigest()
(DEST/'fixed-asm-checks.json').write_text(json.dumps(assembly_guard,indent=2)+'\n')

asset_meta=json.loads((OUT/'psx.json').read_text())
roster=[f['name'] for f in asset_meta['fighters']]
report=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,
    audio_clock={'encoded_hz':AUDIO_RATE,'samples_per_video_field':262,'vertical_slots_decode':True,'hardware_hz':28636360/1820},
    compiler={'version':tool('avr-gcc','--version').splitlines()[0],'c_options':cflags,'c_call_relaxation':True,'function_placement':placement,'cycle_sensitive_assembly':'fixed absolute CALL/JMP encodings; all retained text sections verified against unrelaxed link'},
    asset_bytes=len(pack),uze_bytes=len(uze),uze_sha256=hashlib.sha256(uze).hexdigest(),
    goal_complete=False,production_ready=False,validation_complete=False,cpu_policy='published adapted controller through native input/move rules; exact decision strategy remains experimental',

    build_sources=build_sources,
    fighters=roster,ps1=asset_meta,
    status=f'UMK3 port with {len(roster)} supported fighters in development; source-grounded gameplay fidelity is the target',
    input_capture={'source':'SFA2 input_queue.h, copied unchanged','samples':8,'scratch_offset':192,'clock':'post-vsync snapshots with paused native IRQ low four bits in unused SNES bits; foreground reconstructs full WORD before55Hz conversion','close_filter':'two previous open samples; absolute direction queues retain closes through reactions','command_facing':'strict full native opponent position at button dispatch, independent of sprite facing; equal roots choose left table'},
    input_mapping={'square':'Y','triangle':'X','circle':'A','cross':'B','L1/L2':'L (Run)','R1/R2':'R (Block)'},
    loading={'source':'SFA2 CopyDiskBank sector-aligned reads and resident graphics caching','sector_scratch':'inactive compositor bounds (512 bytes)','spi_write_bytes':128,'retained_assets':'fighter bank, current arena and fight theme','raster_guard':'actual active rendering parameters'},
    palette={'training':'balanced native fighters and arena pixels','neutral_dac':[173,82,91,164],'health_fill':'pale gold','health_damage':'bright red'},
    run_stamina={'native_velocity':0x66666,'full':48,'recovery_delay_fields':40,'clock':'inherited simulation fields'},
    presentation={'target_hz':30,'input_hz':60,'logic_hz':60,'schedule':'consume timestamped input between row jobs; completed images remain for at least two video fields','scene_snapshot':'fighters/freeze/order, projectiles, blood, camera and HUD; independent of subsequent logic updates','overload':'retain every input and process step; display may miss a deadline'},
    native_combat={'normal_variants':12,'fighters':len(roster),'process_rate':60,'button_timestamp_rate':55,'button_clock':'captured WORD IRQ -> floor(irq*55/60), exact rollover and get_tsl zero sentinel; Kano release uses elapsed>80','full_strength':166,'reference':'combat.json','geometry_and_reactions':'reactions.json','air_special_strikes':'extended.json','freeze_fields':156,'minimum_native_damage':1,'protection':'half shift1, quarter shift2, stronger flags retained; retail MK3 half instructions override the incomplete C reducer typo; Cyrax ground throw26/2=13 native points','lethal_chip':'raw chip before protection; f_block retained when guard fails','freeze_motion':'ten +3/0 native integer X cycles, three fields per half, then 96-field hold; retain fraction and object facing','move_steps':'actions.json','base_movement':'movement.json','throws':'throws.json','combos':'combos.json','punches':'punches.json','casts':'casts.json','stationary':'swipe.json','air_followups':'actions.json:air_combo','corner_reactions':'MKREACT cc_*/ken_masters_xfer; native repeated-hit/block counters','body_repell':'MKREPELL 48/51 native pixels; raw 3-pixel repel; half-speed push; vertical grace 38','motion_precision':'native signed 16.16 X/Y through reactions, controlled flights and throw interrupts','cpu_combos':'four sleeps; first graph option on difficulty >=2','normal_return':'terminal wake after final drawable sleep; retract_strike back_to_normal; direct JOYD3/rise for crouch attacks without added stop; queued fastxfer supersedes owner completion','uppercut_wait':'mandatory sleep before native distance69/68 test for miss/hit/block; frozen escape; winner at entry skips wait, later winner does not interrupt existing loop; default recovery setting','block_return':'block_shake terminal stop; direct standing/duck loop with old picture and first sleep; ccp3 terminal takeover stops queued physics and supersedes ordinary input','kano_roll_rules':'UMK3 l_zap>64, ACT_SWEEP guard including hit/block hold; knife timestamp after four-field follow-through, cleared on round_init','cancel_rules':'standing punch/ordinary air-strike separate special gate; direct Ken retains flags, ccp3 takeover adds reacting lock; later corner fastxfer supersedes switch selection; kicks/crouch/elbow/graph locks; landing allow_moves; gup2 special_xfer'},
    independent_frozen_copies={'runtime_command_enabled':True,'drawing_slots':2,'free_projectile_slots':2,'snapshot':'mk_shot_draw records0/1 free,2/3 frozen copies','state':'mk_clone: two12-byte full-root/pose/age/death records','evidence':['clone-complete-checks.json','clone-view-active-checks.json'],'source_order':'Z0 behind fighters; descending native Y and older equal-Y clone in front','freeze_blast':'native12-picture/36-field foreground effect; current-ROM pixel, timing and performance reports required','remaining':'other original visual effects and uncommon interactions require further verification'},
    independent_projectile_transfer={'source':'projectile-transfer.json','behavior':'free projectile contacts fastxfer their victim independently of the firing fighter paired-action subtype','verification':'paired-projectile-matrix-checks.json'},
    native_object_flags={'source':'native-object-flags.json','collision_immunity':'persistent M_NOCOL across TH_NORMAL/TH_SR and independent air-slam flights; cleared by native chores/getup','storage':'native_power bit0 M_NOCOL, bit2 p_power4; no extra SRAM','ordinary_throw':'body_slam_init calls victim back_to_normal and clears both'},
    implemented_specials=['Kano knife/swipe/ball/air slam','Sub-Zero ice/slide/three sky-ice variants/clone','Sonya rings/square wave/bicycle kick/leg grab','Liu Kang high/low/air fireball/flying kick/bicycle kick','Sektor straight/homing rocket and teleport punch','Cyrax net/bombs/teleport/pursuing LP air slam','Stryker high/low grenade/baton trip/baton toss','Smoke spear/teleport/invisibility/Block air throw'],
    controlled_processes={'reference':'actions.json:phase_calls','record_bytes':16,'phases':'native collision pose/Y, assigned X velocity, then post-physics pose/Y','entry_and_contact':'entry-field motion; hit-field stop/recoil replaces queued rush velocity, including zero','grounding':'retain actual final fractional Y','kano_recoil':'continue native roll cursor; away velocity from strict full opponent position independent of sprite facing','liu_distance_programs':31},
    native_cooldowns={'source':'UMK3 MOVES q_robo_net/q_swat_zoom; MKSTAT update_l_block_fk; MKZAP do_proj_robo_net','timestamp_hz':55,'net':80,'net_after_blocked_flip':48,'baton_toss_after_blocked_flip':32,'net_hit_ceiling':3,'storage':'Cyrax net uses his unused zap stamp; Cyrax/Stryker blocked-flip stamps use their unused clone-stamp seats; Sub-Zero decoy stamp remains independent','validation':'source_cooldowns.py and dedicated linked/emulator checks; supplied MK3 inline net timer parameter64 differs from UMK3 C'},
    native_clock={'source':'MKMAIN.H CLOCK_SPEED11; MKMAIN.C master_mercy_entry and round_is_over','fields_per_digit':33,'clock':'queued gameplay process fields, suspended outside active fighting and during pause','timeout':'compare full native strength via HUD quotient and remainder; CPU/versus has same one-on-one interval'},
    native_stance={'reference':'ground.json','fields_per_picture':[f['states']['0']['rate'] for f in json.loads((OUT/'ground.json').read_text())['fighters']],'cycle_fields':[f['states']['0']['length'] for f in json.loads((OUT/'ground.json').read_text())['fighters']],'entry':'retain prior native picture until first stance wake','normal_rules':'resident SPI table; 20-byte compositor-row view','ground_controls':'native standing/duck vectors, rise/unblock/turn sleeps, caller-vector preservation, close priority and entry wakes'},
    sky_ice={'reference':'sky-ice.json','variants':['on','behind','front'],'caster_fields':48,'release_field':21,'drop_delay_fields':8,'drop_velocity':0x95999,'contact_velocity':0x36666,'breakup_fields':27,'geometry':'distinct native STRKTBL18, not forward-ice19','forward_ice_guard':'victim p_hit must be below2; own clone/floor-process exclusions require those moves','targeting':'opponent integer X at release; behind/front use current side; child retains startup object facing','projectile':'independent of caster interruptions; floor keeps fractional Y; collision precedes floor clamp','sounds':'native ochar4 events197..200','rendering':'native forming/caster-side and independent fall/breakup art; source match wakes and signed offscreen clipping'},
    native_projectiles={'reference':'specials.json/casts.json/forming.json','position':'native 16.16 X and integer Y; collision before physics; screen projection only in renderer','animation_rates':[1,4,3,4],'first_wake':'retain final slave/windup picture until first projectile_flight wake','ice':'hold final picture at script END','initial_hits':'Kano explicit initial box; Sonya initial STRKTBL 0x13 before flight 0x12','growth_hits':'Sub-Zero fields 9/12/15/18/21; Liu high 16/20/24/28, low 12/16/20/24; shorter post-release recovery','low_fireball':'FF+LP, 24-field release, 56-field return, native slave offset23/40','slave_roots':'independent forming root/fraction at SLADD/SLANI or Kano setup; older free projectile continues through recast startup','lifetime':'native multipart onscreen test; no fixed timeout or projectile clash','pixels':'per-picture dimensions and native origins; six-byte wire art headers and ten-byte captured drawing records in mk_shot_draw'},
    audio={'ps1_clips':len(json.loads((OUT/'audio.json').read_text())['ps1_clip_indices']),'reference':'audio.json','mixer':'reused MortalKombat/SFA2'},
    title={'reference':'title.json','source':'UMK3 source-repository logo composite, fitted to existing title format','retail_layout_verified':False,'runtime':'reused frontend/SPI loader','start':'either controller'},
    selection={'reference':'selection.json','source':'native PS1 MK3 portraits, marble, stone borders and font','layout':json.loads((OUT/'selection.json').read_text())['layout'],'runtime':'reused frontend/SPI row copy','controls':'directions move; Select toggles CPU/versus'},
    victory={'reference':'victory.json','source':'MKCANNED.C:victory_animation and supplied native fighter scripts','clock':'simulation fields, survives flawless announcement','finish_window':'preserve winner process and command queue through normal recovery; dizzy loser disables buttons/blocking; native close filter handles held killing buttons'},
    air_slam={'reference':'air-slam.json','kano':{'command':'Block close (physical R)','owner_holds':[8,2,2,10],'paired_release':12,'owner_fall_start':22,'damage':16},'robots':{'smoke':'Block close; body-grab cursor then six paired writes; common_slam32; release29/drop39','cyrax':'Down/Forward/Block; three-field pause, integer-root pursuit and six close wakes; close LP free transfer; release21/drop31; explicit p_hit/p_damage25','miss':'native flip-kick picture, retained velocity plus gravity, six-field landing','source':'source_robot_air.py/source_robo_pursuit.py, checked MKSLAM/MKPROP/MOVES and supplied PS1 tables'},'motion':'shared controlled flight, paired-object writes and independent victim release/getup','remaining':'victim group2 voice and shared forced-picture persistence audit'},
    unfinished_gameplay=['Supplied MK3 disc/incomplete C checkout lack UMK3 gun assets, upball command definitions and expanded combo definitions; upball physics and reused flip artwork are available','CPU policy is adapted; original decision trees are not replicated','Remaining native move voices, effects and uncommon cross-controller interactions are not all verified','Display target30Hz is not consistently reached; input/logic must remain60Hz','Full retail UMK3 and real-hardware validation remain unavailable'],
    native_cyrax={'net':'first sleep before stumble picture; stop42..80 from live distance52, then32 still fields and native air fall; does not add p_hit; blocks disabled and noflip cleared','net_cooldowns':'UMK3 native55Hz net80 and blocked angled air attack48','bombs':'global2 collision children independent of normal net, full16.16 roots,52 Y-fraction paths, successful/dud holds22/18, five slept blast checks','body_slam':'native gravity0x16199, paired writes14/18/22/26/30/34/38, velocity copying retains recipient gravity, release43 and backup57..62; UMK3 damage/protection distinguished from supplied MK3'},
    native_cpu_difficulty={'reference':'cpu-rules.json','profiles':json.loads((OUT/'cpu-rules.json').read_text())['port_levels'],'combo_sleep_fields':4,'combo_cutoff':'Compare native diff against2, not the port profile index','frontend':'Normal profile1 selects native column4; other profiles are not exposed by the current frontend','remaining':'Native decision/process trees and RNG remain adapted'},
    storage={'immutable_rules_cache_bytes':int(re.search(r'#define MK_RUNTIME_BYTES (\d+)',(OUT/'runtime_assets.h').read_text())[1]),'timer_font_cache_bytes':50,'normal_collision':'normal/extended strikes share row+60; no ten-byte normal strike local under the audio ISR','renderer':'15..125 native actor rows; dirty history doubles as prior silhouette scratch','single_file':'packrom dependency=UMK3.ALL; padded61440-byte ROM plus complete embedded payload'},
    native_world={'reference':'world.json:physics','positions':'signed 16.16 native world roots and camera','round_starts':[76,243],'fighter_padding':[46,38],'max_separation':243,'ordering':'process velocity, scroller, repell, integer bounds, X integration','camera':'native dead zones, speed ceiling table, fractional scroll and edge overshoot','horizontal_velocity':'distinct p1/p2_xvel requests and actual obj->oxvel; repell rebuilds actual each field; bounds clamp actual only; stop_me clears both','scratch':'requests cache28..35 saved across FATFS loading; actual cache158..165'},
    native_arenas={'count':11,'reference':'world.json','source':'supplied MK3 disc','runtime':'reused MortalKombat two-plane SPI renderer'},
    unfinished_assets=['remaining arena animation effects (except rooftop fire and Temple wall torches) and UMK3-exclusive stages absent from supplied MK3 disc'],
    optional_omissions=['campaign','bosses','morphs','extra roster','fatalities','network'])
if options.network:
    report['optional_omissions']=[o for o in report['optional_omissions'] if o!='network']+['CPU opponent','pause menu']
    report['network']={'rom':NAME+'.UZE','transport':'Uzenet UART v4 (uzenet-main client)','policy':'delay lockstep, rollback window 0, automatic delay up to 4',
        'desync_check':'CRC-32 of the fight state every 64 agreed steps','verification':'tools/check_network_game.py'}
(DEST/'build.json').write_text(json.dumps(report,indent=2)+'\n')
verification=DEST/'verification.json'
if verification.exists():
    previous=json.loads(verification.read_text())
    if previous.get('uze_sha256')!=report['uze_sha256']:
        verification.write_text(json.dumps(dict(passed=False,goal_complete=False,
            uze_sha256=report['uze_sha256'],status='New candidate awaits matched-ROM gameplay checks',
            previous_verified_uze_sha256=previous.get('uze_sha256') if previous.get('passed') else previous.get('previous_verified_uze_sha256')),indent=2)+'\n')
reuse=[]
for path in sorted((ROOT/'actor_video').rglob('*')):
    old=ROOT.parent/'MortalKombat'/path.relative_to(ROOT)
    if path.is_file() and old.is_file():
        a,b=path.read_bytes(),old.read_bytes()
        reuse.append(dict(path=str(path.relative_to(ROOT)),base_sha256=hashlib.sha256(b).hexdigest(),
            port_sha256=hashlib.sha256(a).hexdigest(),unchanged=a==b,bytes=len(a)))
(DEST/'reuse.json').write_text(json.dumps(dict(base=str(BASE.parent.parent/'actor_video'),files=reuse,
    unchanged_files=sum(r['unchanged'] for r in reuse),inherited_files=len(reuse)),indent=2)+'\n')

release=ROOT/'default';release.mkdir(exist_ok=True)
if not options.no_install:shutil.copy2(DEST/(NAME+'.UZE'),release/(NAME+'.UZE'))
print(json.dumps({k:v for k,v in report.items() if k!='ps1'},indent=2))
