"""Build independent fighters using SFA2's packed SPI compositor."""
import argparse,hashlib,json,os,re,struct,subprocess,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors'
parser=argparse.ArgumentParser()
parser.add_argument('--with-intro',action='store_true',help='Include and play the commercial; omitted by default for testing.')
parser.add_argument('--sfa-background',action='store_true',help='Use precomposed arenas with row scrolling; simplify overlapping parallax.')
parser.add_argument('--native-parallax',dest='sfa_background',action='store_false',help='Retain separate native background planes at a lower drawing rate.')
parser.set_defaults(sfa_background=True)
options=parser.parse_args()
EXE='.exe' if os.name=='nt' else ''
BIN=Path(os.environ.get('AVR_BIN','C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin' if EXE else '/usr/bin'))
from project_paths import SDK, FIRMWARE
KERNEL=SDK/'kernel'
from cache_pause import generate as cache_pause
from pack_fatal_runtime import generate as pack_fatal_runtime
fatalities=pack_fatal_runtime(OUT)
cache_pause(OUT)
from network_frontend import generate as network_frontend
network_frontend(OUT)
from compact_strikes import generate as compact_strikes
compact_strikes(OUT)
from export_sweep_rules import generate as export_sweep_rules
export_sweep_rules(OUT)
from compact_walk import generate as compact_walk
compact_walk(OUT)
# Wider combat buffers must stay below every persistent frontend/jump cache.
front_header=(OUT/'front_assets.h').read_text()
effects_header=(OUT/'presentation_assets.h').read_text()
effects_slot=int(re.search(r'MK_EFFECTS_SLOT (\d+)UL',effects_header)[1])
effects_size=int(re.search(r'MK_EFFECTS_BYTES (\d+)UL',effects_header)[1])
assert effects_slot>=63*65536+32768+22528 and effects_slot+effects_size<=64*65536
def front_constant(name):
    return int(re.search(r'^#define '+name+r' (\d+)UL$',front_header,re.M)[1])
retained=[(front_constant('MK_BATTLE_CACHE'),16+412*80),
          (front_constant('MK_VS_CACHE'),front_constant('MK_VS_CACHE_BYTES'))]
assert all(r['slot']+r['bytes']<=62*65536-200 or r['slot']>=62*65536 for r in json.loads((OUT/'assets.json').read_text())['directional_jump_extra'])
retained += [(r['slot'],r['bytes']) for r in json.loads((OUT/'assets.json').read_text())['directional_jump_extra']]
for bank in (61,62):
    for address,length in retained:
        assert bank*65536+16384<=address or address+length<=bank*65536,(bank,address,length)
from pack_native_sweeps import generate as pack_native_sweeps
pack_native_sweeps(OUT)
from install_recovery_audio import generate as install_recovery_audio
install_recovery_audio(OUT)
from pack_native_recovery import generate as pack_native_recovery
pack_native_recovery(OUT)
from pack_native_jump_recovery import generate as pack_native_jump_recovery
pack_native_jump_recovery(OUT)
from install_slide_recovery import generate as install_slide_recovery
install_slide_recovery(OUT)
from install_rush_rules import generate as install_rush_rules
install_rush_rules(OUT)
from install_torpedo_recoil import generate as install_torpedo_recoil
install_torpedo_recoil(OUT)
from install_torpedo_miss import generate as install_torpedo_miss
install_torpedo_miss(OUT)
from compact_combat_bitmaps import generate as compact_combat_bitmaps
compact_combat_bitmaps(OUT)
from install_torpedo_hit import generate as install_torpedo_hit
install_torpedo_hit(OUT)
from install_torpedo_hit_recoil import generate as install_torpedo_hit_recoil
install_torpedo_hit_recoil(OUT)
from install_torpedo_drain import generate as install_torpedo_drain
install_torpedo_drain(OUT)
from install_torpedo_partial import generate as install_torpedo_partial
install_torpedo_partial(OUT)
from install_damage_queues import generate as install_damage_queues
install_damage_queues(OUT)
from install_sonya_moves import generate as install_sonya_moves,victims as install_sonya_victims
install_sonya_moves(OUT)
fatalities=install_sonya_victims(OUT,fatalities)
from install_rush_timelines import generate as install_rush_timelines
install_rush_timelines(OUT)
from linear_tables import generate as linear_tables
linear_tables(OUT)
combat=(OUT/'MK.DAT').read_bytes();frontend=(OUT/'FRONT.DAT').read_bytes()
audio=(OUT/'AUDIO.DAT').read_bytes()
# Audio size can change without changing any arena pixels. Keep their RAM
# placement synchronized before selecting the native or precomposed renderer.
audio_meta=json.loads((OUT/'audio.json').read_text())
world_meta=json.loads((OUT/'world.json').read_text());world_meta['slot']=(audio_meta['end']+1023)//1024*1024
(OUT/'world.json').write_text(json.dumps(world_meta,indent=2))
world_path=OUT/'world_assets.h';world_path.write_text(re.sub(r'MK_WORLD_SLOT \d+UL','MK_WORLD_SLOT '+str(world_meta['slot'])+'UL',world_path.read_text()))
if options.sfa_background:
    from precompose_world import generate as precompose_world
    precompose_world(OUT)
world=(OUT/('WORLD_FAST.DAT' if options.sfa_background else 'WORLD.DAT')).read_bytes()
world_header=(OUT/('world_fast_assets.h' if options.sfa_background else 'world_assets.h')).read_text()
scene_slot=61*65536-16384
world_slot=int(re.search(r'MK_WORLD_SLOT (\d+)UL',world_header)[1])
world_sizes=list(map(int,re.findall(r'(\d+)UL',re.search(r'mk_world_sizes[^=]*=\{([^}]+)',world_header)[1])))
assert world_slot+max(world_sizes)<=scene_slot
assert audio_meta['end']<=world_slot,'Stage music overlaps arenas'
assert scene_slot+128*80<=61*65536-4096
assert all(scene_slot+128*80<=a or a+n<=scene_slot for a,n in retained)
commercial=(OUT/"COMMERCIAL.DAT").read_bytes() if options.with_intro else b''
bosses=(OUT/'BOSSES.DAT').read_bytes()
combat_meta=json.loads((OUT/'assets.json').read_text())
if 'punch_extra' in combat_meta:
    extra=combat_meta['punch_extra'];boss_meta=json.loads((OUT/'bosses.json').read_text())
    assert extra['bytes']==(OUT/'PUNCH_EXTRA.DAT').stat().st_size
    assert boss_meta['base']+len(bosses)<=extra['slot']
    assert boss_meta['base']+4*69632<=extra['slot'], 'Endurance throw-victim cache overlaps punches'
    assert extra['slot']+extra['bytes']<=boss_meta['limit'], 'Punches overlap announcer audio'
# The optional movie retains its exporter padding; relocate its disk address
# after runtime asset packing rather than seeking into the source archive layout.
if options.with_intro:
    cm=json.loads((OUT/'commercial.json').read_text())
    padding=cm['bytes']-cm['frames']*cm['packet_bytes']
    assert 0<=padding<512
    h=OUT/'commercial_assets.h'
    h.write_text(re.sub(r'MK_COMMERCIAL_DISK \d+UL',
        f'MK_COMMERCIAL_DISK {len(combat)+len(frontend)+len(audio)+len(world)+len(fatalities)+len(bosses)+padding}UL',h.read_text()))
from fighter_load_map import generate as generate_load_map
from precolor_reptile import generate as precolor_reptile
reptile=precolor_reptile(OUT)
combat=(OUT/'MK.DAT').read_bytes()  # Includes inline Reptile frames.
load_map=generate_load_map(OUT)
cue_start=audio_meta['cues_slot'];cue_end=cue_start+audio_meta['cues_bytes']
assert boss_meta['base']+max(len(bosses),len(reptile),4*69632)<=cue_start
assert cue_end<=extra['slot'],'Combat audio overlaps punch/reaction cache'
pack=b''.join((combat,frontend,audio,world,fatalities,bosses,commercial,reptile,load_map))
(OUT/'MK.ALL').write_bytes(pack)
from compact_front_metadata import generate as compact_front_metadata
compact_front_metadata(OUT)
from scanout_kernel import generate as generate_kernel
generate_kernel(OUT)

# Measured on the pinned avr-gcc 5.4 build: each option shrinks the linked image.
SIZE_FLAGS=['-mstrict-X','-fno-ssa-phiopt','-fno-tree-pre','-fira-region=all','-fno-tree-dominator-opts','-fno-ipa-cp']

def tool(name,*args):
    r=subprocess.run([str(BIN/(name+EXE)),*map(str,args)],capture_output=True,text=True)
    if r.returncode:
        raise RuntimeError(r.stdout+r.stderr)
    return r.stdout

flags=['-mmcu=atmega644','-Os','-flto','-fno-ipa-sra','-fno-move-loop-invariants','-fno-tree-loop-optimize','-fno-tree-forwprop','-finline-limit=2','-mcall-prologues',*SIZE_FLAGS,'-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT=128','-DVIDEO_MODE_PATH='+str(ROOT/'actor_video').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
network=os.environ.get('MK_NET','1')=='1'
flags+=['-DMK_SFA_BACKGROUND='+str(int(options.sfa_background))]
flags+=['-DMK_NET='+str(int(network))]
flags+=['-DMK_ASM_SPAN='+os.environ.get('MK_ASM_SPAN',str(int(options.sfa_background)))]
if network:
    flags+=['-I'+str(FIRMWARE/'client'),'-I'+str(FIRMWARE/'include')]
    digest=hashlib.sha256(b'MK scaled rollback 1')
    for path in sorted((ROOT/'actor_video').rglob('*')):
        if path.is_file():digest.update(path.name.encode()+b'\0'+path.read_bytes())
    digest.update(pack)
    (OUT/'network_compat.h').write_text('#define MK_NET_COMPAT_BYTES '+','.join(map(str,digest.digest()[:4]))+'\n')
from stream_diskio import generate
flags.append('-DMK_SKIP_INTRO='+str(int(not options.with_intro)))
generate(KERNEL,OUT)
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',ROOT/'actor_video/mixer/three.s',KERNEL/'spiram.s',OUT/'pff.c',OUT/'diskio.c',ROOT/'actor_video/main.c']
sources.append(ROOT/'actor_video/compositor.S')
if network:
    kernel=(KERNEL/'uzeboxVideoEngineCore.s').read_text()
    assert kernel.count('sync_end:')==1
    # The outer VSYNC handler falls through here with nested interrupts enabled.
    kernel=kernel.replace('sync_end:', '\trjmp .Lmk_sync_restore\nsync_end:\n'
                          '\tcall NetworkUartBlank\n.Lmk_sync_restore:')
    (OUT/'uzeboxVideoEngineCore.s').write_text(kernel)
    sources[0]=OUT/'uzeboxVideoEngineCore.s'
    # During UART service a parser fault publishes PHASE only. The ISR
    # observes it and releases PA7. The disabled-UART handshake still owns PA7.
    minimal=(FIRMWARE/'client/un_minimal_avr.S').read_text()
    fault='    std Z+PHASE,r24\n    std Z+READY,r1\n    clr r24'
    assert minimal.count(fault)==1
    minimal=minimal.replace(fault, '    std Z+PHASE,r24\n    clr r24\n'
        '    lds r18,_SFR_MEM_ADDR(UCSR0B)\n    sbrc r18,RXEN0\n    rjmp .Lreturn\n'
        '    std Z+READY,r1')
    (OUT/'un_minimal_avr.S').write_text(minimal)
    sources += [FIRMWARE/'client/un_uart_avr.c',OUT/'un_minimal_avr.S',ROOT/'actor_video/rollback.S']
objects=[]
movement_header=OUT/'movement_assets.h'
movement_header.write_text(movement_header.read_text().replace('static const u8 mk_movement_lengths','DRAW_LINK const u8 mk_movement_lengths'))
physics_header=OUT/'physics_assets.h'
physics_header.write_text(physics_header.read_text().replace('static const u8 mk_walk_active','DRAW_LINK const u8 mk_walk_active'))
for source in sources:
    obj=OUT/(source.stem+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    if source.suffix.lower()=='.s':
        assembly=tool('avr-gcc',*flags,'-x','assembler-with-cpp','-E',source)
        assembly=re.sub(r'(?m)^(\s*)(jmp|call)\s+([^;\n]+)',lambda m:m[1]+'.word '+('0x940c' if m[2]=='jmp' else '0x940e')+',pm('+m[3].strip()+')',assembly)
        safe=OUT/(source.stem+'-fixed.s');safe.write_text(assembly)
        tool('avr-gcc',*flags,'-x','assembler','-c',safe,'-o',obj)
    else:tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=OUT/'MK.elf'
tool('avr-gcc','-mmcu=atmega644','-Os','-flto','-fno-ipa-sra','-fno-move-loop-invariants','-fno-tree-loop-optimize','-fno-tree-forwprop','-finline-limit=2','-mcall-prologues',*SIZE_FLAGS,'-Wl,--gc-sections,--relax','-Wl,-Map='+str(OUT/'MK.map'),*objects,'-o',elf)
def merge_state_ranges():
    """Fill net_state with the merged SRAM ranges of every NET_STATE variable."""
    names=re.findall(r'^ +NET_STATE\((\w+)\)',(ROOT/'actor_video/rollback.inc').read_text(),re.M)
    table={}
    for line in tool('avr-nm','-S',elf).splitlines():
        p=line.split()
        if len(p)==4:table.setdefault(re.sub(r'\.lto_priv\.\d+$','',p[3]),[]).append((int(p[0],16),int(p[1],16)))
    spans=[]
    for name in names:
        assert len(table.get(name,[]))==1,('Rollback variable',name,table.get(name));spans+=table[name]
    ranges=[]
    for start,size in sorted(spans):
        if ranges and ranges[-1][0]+ranges[-1][1]==start:ranges[-1][1]+=size
        else:ranges.append([start,size])
    (at,size),(count_at,_)=table['net_state'][0],table['net_state_count'][0]
    assert len(names)==98 and len(ranges)<=size//3 and all(n<256 for _,n in ranges),('Rollback ranges',len(names),ranges)
    records=b''.join(struct.pack('<HB',a&0xffff,n) for a,n in ranges).ljust(size,b'\0')
    blob=bytearray(elf.read_bytes());header=tool('avr-objdump','-h','-j','.text',elf)
    _,vma,_,offset=re.search(r'\.text\s+(\w+)\s+(\w+)\s+(\w+)\s+(\w+)',header).groups()
    for address,data in ((at,records),(count_at,bytes([len(ranges)]))):
        p=int(offset,16)+address-int(vma,16);blob[p:p+len(data)]=data
    elf.write_bytes(blob)
if network:merge_state_ranges()
for fmt,ext in [('binary','bin'),('ihex','hex')]:
    tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'MK.{ext}')
(OUT/'MK.sym').write_text(re.sub(r'\.lto_priv\.\d+', '', tool('avr-nm','-n','-S',elf)))
mask_address=int(re.search(r'^([0-9a-f]+)\s+\w\s+walk_blend_masks$',(OUT/'MK.sym').read_text(),re.M)[1],16)
assert (OUT/'MK.bin').read_bytes()[mask_address:mask_address+256]==bytes((240 if not v&240 else 0)|(15 if not v&15 else 0) for v in range(256)), 'SPI blit lookup contents'
(OUT/'MK.lss').write_text(tool('avr-objdump','-d','-z',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0)
sram=sizes.get('.data',0)+sizes.get('.bss',0)
assert flash<=61440 and sram<4096,(flash,sram)
(OUT/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
(OUT/'gameinfo.properties').write_text('name=MK enhanced port\nauthor=Uzebox port study\nyear=2026\nesp8266=default\nspiram=64\nicon=icon.raw\ndependency=MK.ALL\n')
r=subprocess.run([str(Path(os.environ.get('PACKROM',str(SDK/'tools/packrom'/('packrom'+EXE))))),'MK.hex','MORTALK1.UZE','gameinfo.properties'],cwd=OUT,capture_output=True,text=True)
(OUT/'packrom.log').write_text(r.stdout+r.stderr);r.check_returncode()
rom=(OUT/'MK.bin').read_bytes();uze=(OUT/'MORTALK1.UZE').read_bytes()
assert uze[:7]==b'UZEBOX\1' and uze[512:512+len(rom)]==rom
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert struct.unpack_from('<I',uze,405)[0]==len(pack) and uze[61952:]==pack

report=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,asset_bytes=len(pack),combat_asset_bytes=len(combat),frontend_asset_bytes=len(frontend),audio_asset_bytes=len(audio),world_asset_bytes=len(world),commercial_asset_bytes=len(commercial),peak_resident_asset_bytes=max(len(combat),len(frontend))+json.loads((OUT/'audio.json').read_text())['resident_bytes']+max(c['bytes'] for c in json.loads((OUT/'audio.json').read_text())['clips'][:3])+max(s['bytes'] for s in json.loads((OUT/'world.json').read_text())['stages']),framebuffer_bytes=32768,uze_sha256=hashlib.sha256(uze).hexdigest())
report['intro_enabled']=options.with_intro
report['background_mode']='sfa-single-plane' if options.sfa_background else 'native-parallax'
report['network_enabled']=network
if network:
    symbols={p[-1]:int(p[0],16) for line in (OUT/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
    count=rom[symbols['net_state_count']]
    state_bytes=sum(rom[symbols['net_state']+3*i+2] for i in range(count))
    assert state_bytes<=512
    report['rollback']=dict(protocol='SFA2 UART v4',prediction_fields=4,snapshot_slots=8,snapshot_bytes=state_bytes,spi_bank=63,reserved_spi_bytes=4096,checksum_interval=64)
report['fighter_load_map_bytes']=len(load_map)
report['fatality_packing']=json.loads((OUT/'fatal-runtime.json').read_text())
fatal_meta=json.loads((OUT/'fatalities.json').read_text());audio_meta=json.loads((OUT/'audio.json').read_text())
boss_meta=json.loads((OUT/'bosses.json').read_text())
assert boss_meta['base']+len(bosses)+16384<=boss_meta['limit']
assert 63*65536+32768+11264<=64*65536
report.update(fatality_asset_bytes=len(fatalities),fatality_variants=len(fatal_meta['clips']),fatality_working_bytes=22528,boss_asset_bytes=len(bosses),reptile_cache_bytes=len(reptile),reptile_opponent_only=True,hidden_fighters=['Goro','Shang Tsung'])
(OUT/'build.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
