"""Maximum tile-load render deadlines on the unmodified production AVR ROM.

Requires AVR binutils on PATH; defaults to the current CUEX checkout. Instrument only a private
emulator copy. No screenshots, visibility thresholds or host-wall-clock timing.
"""
from pathlib import Path
import argparse,bisect,csv,hashlib,json,os,re,shutil,subprocess,tempfile
import cuex_source

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--attempts',type=int,default=4000)
parser.add_argument('--profile',action='store_true',help='Collect exclusive instruction-cycle costs during preparation')
parser.add_argument('--bot-budget',action='store_true',help='Also timestamp production input/physics calls outside the render guard')
parser.add_argument('--footer-load',action='store_true',help='Force one inked chat-footer row on every maximum-load update')
parser.add_argument('--chat-flow',action='store_true',help='Deliver and acknowledge a 128-byte channel-zero message over framed UART')
parser.add_argument('--decorations',action='store_true',help='Vary primary load and validate optional butterfly pixels and hot heads')
parser.add_argument('--suite',choices=('baseline','search'),default='baseline',help='Original four layouts or expanded deterministic adversarial search')
parser.add_argument('--seed',type=lambda v:int(v,0),default=1,help='32-bit seed for the search suite')
parser.add_argument('--network',choices=('off','host','client'),default='off',help='Synthetic established session using production service/pump and baud-paced framed UART traffic')
parser.add_argument('--network-drain-audit',action='store_true',help='Client only: after freezing timing results, stop peer offers and verify all offered records drain through production service')
parser.add_argument('--input-latency',action='store_true',help='Client only: timestamp sampled input, complete FIFO enqueue and UART transmission under the normal worst render load')
parser.add_argument('--rom',type=Path,default=root/'default/JUMPNBMP.UZE')
parser.add_argument('--elf',type=Path,default=root/'default/JumpnBump.elf')
parser.add_argument('--build',type=int,default=None,help='Label a retained baseline build')
parser.add_argument('--output',type=Path,default=root/'tests/build/render-deadline')
args=parser.parse_args();assert args.attempts>0
assert not args.chat_flow or (args.network!='off' and not args.footer_load)
assert not args.network_drain_audit or args.network=='client'
assert not args.input_latency or args.network=='client'
build_label=args.build if args.build is not None else json.loads((root/'official-rom.json').read_text())['build']
assert 0<=args.seed<=0xffffffff
src=cuex_source.select()
out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
(out/'results.json').write_text(json.dumps({'passed':False,'complete':False,'requested_attempts':args.attempts})+'\n')
core=out/'core';core.mkdir(exist_ok=True)
for p in src.glob('*.h'):shutil.copyfile(p,core/p.name)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_ctr.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
core_record=cuex_source.fingerprint(src,names)
for n in names:shutil.copyfile(src/n,core/n)
stub=core/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True)
(stub/'SDL.h').write_text('typedef union {unsigned type;} SDL_Event;\n')
(core/'stubs.c').write_text((root/'tools/spring_stress_stubs.c').read_text())
elf=args.elf.resolve();rom=args.rom.resolve()
def run(a):return subprocess.check_output([str(v) for v in a],text=True)
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
binary=out/'linked.bin'
subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(binary)],check=True)
rom_bytes=rom.read_bytes()
assert rom_bytes[512:512+binary.stat().st_size]==binary.read_bytes(),'ELF/ROM mismatch'
mapping={'S_STAGE':'jnb_un_stage','S_LOADED':'jnb_audio_loaded','S_PLAYER':'player',
         'S_ENABLED':'player_enabled','S_ACTIVE':'jnb_un_active','S_TEAMS':'teams',
         'S_CAMERA_X':'camera_px','S_CAMERA_Y':'camera_py','S_SPRITES':'jnb_m18_sprites',
         'S_SPRING':'jnb_spring_frame','S_SHOWN':'jnb_spring_shown',
         'S_LOADING':'m18_loading_raster','S_READY':'rcproam_vm_ready',
         'S_TILES':'rcproam_vm_ram_tile_used','S_OVERFLOW':'m18_sprite_overflow',
         'S_EFFECT':'effect_request','S_MUSIC':'jnb_music_available'}
mapping.update(S_EDGE_X='edge_cache_tx',S_EDGE_Y='edge_cache_y',S_HUD='hud_score_cache')
if args.footer_load or args.chat_flow:
    mapping.update(S_UI_MENU='jnb_ui_menu',S_UI_OWNER='jnb_ui_owner',S_UI_ROW='jnb_ui_row',S_CHAT_FLAGS='jnb_chat_flags',S_CHAT_STAMP='jnb_chat_stamp',S_VSYNC='vsync_counter')
if args.bot_budget:mapping['S_BOT_ENABLED']='bot_enabled'
if 'JnbButterflies' in symbols:
    mapping.update(S_BUTTERFLY='jnb_butterfly_drawn',S_GAME_FRAME='jnb_frame_counter',S_HOT_ROWS='rcproam_vm_hot_rows')
assert not args.decorations or 'JnbButterflies' in symbols
mapping.update(S_RUN_START='rcproam_vm_row_start',S_RUN_COUNT='m18_raster_run_count',
               S_STREAM='rcproam_vm_row_stream',S_RAMBASE='rcproam_vm_ram_tiles',S_BANKS='jnb_ram_banks',
               S_EDGE_POINTERS='m18_exact_edge_ptrs')
if args.network!='off':
    mapping.update(S_LOCAL_MASK='jnb_un_local_mask',S_NETWORK_MASK='jnb_un_network_mask',
                   S_CAPTURE='capture_pending',S_NET_RUN='run',S_NET_CHANGED='changed',
                   S_RX_UPDATES='jnb_net_rx_updates')
if args.input_latency:
    mapping.update(S_TX_HEAD='uart_tx_head',S_TX_BUF='uart_tx_buf',S_JOYPAD='joypad1_status_lo')
header=''.join(f'#define {k} {symbols[v]&4095}\n' for k,v in mapping.items())
header+=f'#define STACK_FLOOR {symbols["__bss_end"]&65535}\n'
header+=''.join(f'#define {k} {symbols[v]}\n' for k,v in {
    'FLASH_PIXELS':'jnb_m18_player_pixels','FLASH_MASKS':'jnb_m18_player_masks',
    'FLASH_PALETTES':'jnb_m18_material_palettes_flash','FLASH_HUD_ROWS':'jnb_audio_digits_rows',
    'FLASH_HUD_COLS':'jnb_hud_score_x','FLASH_BG_PIXELS':'jnb_exact_row_pixels'}.items())
header+=f'#define FLASH_FG_PRESENCE {symbols["jnb_foreground_presence"]}\n'
header+=f'#define DEADLINE_PROFILE {int(args.profile)}\n'
header+=f'#define DEADLINE_BOT_BUDGET {int(args.bot_budget)}\n'
header+=f'#define DEADLINE_DECORATIONS {int(args.decorations)}\n#define HAS_BUTTERFLY {int("JnbButterflies" in symbols)}\n'
if 'JnbButterflies' in symbols:
    from PIL import Image
    image=Image.open(root/'data/resources/png/sprites.png').convert('RGBA')
    frames=[]
    for n in range(156,162):
        values=[]
        for y in range(8):
            for x in range(8):
                r,g,b,a=image.getpixel(((n%2)*8+x,(n//2)*8+y));v=((b>>6)<<6)|((g>>5)<<3)|(r>>5)
                values.append(207 if a<128 or v in (199,207) else v)
        frames.append(values)
    header+='static const unsigned char butterfly_artwork[6][64]={'+','.join('{'+','.join(map(str,f))+'}' for f in frames)+'};\n'
header+=f'#define DEADLINE_SEARCH {int(args.suite=="search")}\n#define DEADLINE_SEED {args.seed}U\n'
header+=f'#define DEADLINE_NETWORK {("off","host","client").index(args.network)}\n'
header+=f'#define DEADLINE_DRAIN_AUDIT {int(args.network_drain_audit)}\n'
header+=f'#define DEADLINE_INPUT_LATENCY {int(args.input_latency)}\n'
header+=f'#define HAS_EDGE_CACHE {int("JnbBuildEdgeCache" in symbols)}\n'
header+=f'#define PACKED_SOURCE_ROWS {int("M18PackedSourceRows" in symbols)}\n'
header+=f'#define PACKED_STATUS_FONT {int("JnbPackedStatusFont" in symbols)}\n'
header+=f'#define BUTTERFLY_MOTION {int("JnbButterflyAdvance" in symbols)}\n'
header+=f'#define FOOTER_LOAD {int(args.footer_load)}\n'
header+=f'#define CHAT_FLOW {int(args.chat_flow)}\n'
if args.footer_load or args.network!='off':
    header+=f'#define FLASH_FONT {symbols["net_font"]}\n#define FLASH_NET_ROWS {symbols["net_rows"]}\n'
header+=f'#define OPAQUE_CELLS {int("M18OpaqueCellMode" in symbols)}\n'
# Derive the complete guard interval from the linked main, including service,
# descriptor preparation and the final audio refill, rather than timing only
# jnb_commit_render_state_m18 or polling the guard once per emulated scanline.
dis=run(['avr-objdump','-d',elf])
main=dis.split('<main>:',1)[1].split('\n\n',1)[0]
instructions=[]
for line in main.splitlines():
    m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(.*)',line)
    if m:instructions.append((int(m[1],16),len(m[2].split()),m[3]))
commit=next(i for i,(_,_,s) in enumerate(instructions) if '<jnb_commit_render_state_m18>' in s)
gate=f'0x{symbols["m18_loading_raster"]&4095:04X}'
begin=next(p for p,_,s in reversed(instructions[:commit]) if s.startswith('sts') and gate in s and not re.search(r', r1(?:\s|$)',s))
end=next(p for p,_,s in instructions[commit+1:] if s.startswith('sts') and gate in s and re.search(r', r1(?:\s|$)',s))
pcs={'PC_BEGIN':begin,'PC_END':end,'PC_COMMIT':symbols['jnb_commit_render_state_m18'],
     'PC_RASTER':symbols['sub_video_mode_rcproam']}
if args.bot_budget:
    for label,name in [('INPUT','JnbCollectInput' if args.network=='off' else 'JnbApplyInputPads'),('PHYSICS','JnbStepPlayers')]:
        body=dis.split('<'+name+'>:',1)[1].split('\n\n',1)[0]
        returns=re.findall(r'^\s*([0-9a-f]+):[^\n]*\bret\b',body,re.M)
        assert len(returns)==1,(name,returns)
        pcs['PC_SIM_'+label]=symbols[name]
        pcs['PC_SIM_'+label+'_RET']=int(returns[0],16)
if args.network!='off':
    pcs['PC_NET_PUMP']=symbols['JnbUzeNet_Pump']
    pcs['PC_STATS']=symbols['JnbStatsHud']
    header+=f'#define FLASH_STATS_ROWS {symbols["jnb_stats_rows"]}\n'
if args.input_latency:pcs['PC_INPUT_FIELD']=symbols['JnbUzeNet_Field']
if args.network!='off':
    pcs['PC_NET_SERVICE']=symbols['JnbUzeNet_Service']
    service_call=next((p,size) for p,size,s in instructions if begin<p<end and '<JnbUzeNet_Service>' in s)
    pcs['PC_NET_SERVICE_RETURN']=service_call[0]+service_call[1]
    pump_calls=[]
    for line in dis.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(.*)',line)
        if m and re.match(r'(?:r?call)\s',m[3]) and '<JnbUzeNet_Pump>' in m[3]:
            pump_calls.append(int(m[1],16)+len(m[2].split()))
    assert len(pump_calls)==1,pump_calls
    pcs['PC_NET_PUMP_RETURN']=pump_calls[0]
header+=''.join(f'#define {k} {v//2}\n' for k,v in pcs.items())
(core/'deadline_symbols.h').write_text(header)
shutil.copyfile(root/'audio/jnb_edge_cache.h',core/'jnb_edge_cache.h')
shutil.copyfile(root/'network/jnb_net_memory.h',core/'jnb_net_memory.h')
shutil.copyfile(root/'tools/input_latency.h',core/'input_latency.h')
stubs=(core/'stubs.c').read_text().replace('unsigned cu_esp_uzebox_status(){return 32;}','')
stubs=stubs.replace('unsigned cu_esp_uzebox_read_ready(){return 0;}','')
stubs=stubs.replace('unsigned cu_esp_uzebox_write_ready(){return 1;}','')
for name in ('cu_esp_uzebox_write','cu_esp_uzebox_read'):
    stubs=stubs.replace('STUB('+name+')','')
(core/'stubs.c').write_text(stubs)
p=core/'cu_avr_n.h';s=p.read_text();needle=' /* GDB stuff should be added here later */';assert needle in s
condition=' || '.join(f'(cpu_state.pc&32767U)=={v//2}U' for v in pcs.values())
s=s.replace(needle,' extern void jnb_deadline_hook(unsigned); extern unsigned jnb_deadline_stop;\n'
    f' if({condition})jnb_deadline_hook(cpu_state.pc&32767U);\n'
    # If the final late attempt completes here, let this two-clock STS
    # actually clear the guard before freezing at the following instruction.
    f' if(jnb_deadline_stop && (cpu_state.pc&32767U)!={end//2}U){{ UPDATE_HARDWARE; return; }}\n'+needle,1)
p.write_text(s)
p=core/'cu_avr.c';s=p.read_text()
call='cu_avr_exec();       /* Note: This inlines as only this single call exists */'
assert s.count(call)==2
s=s.replace(call,'{ extern void jnb_deadline_account(unsigned,unsigned); unsigned p=cpu_state.pc&32767U, c=cpu_state.cycle; cu_avr_exec(); jnb_deadline_account(p,(unsigned)(cpu_state.cycle-c)); }')
p.write_text(s)
runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-deadline-core-') as temp:
    local=Path(temp)/'core';shutil.copytree(core,local)
    subprocess.run(['cc','-O2','-w','-I'+str(local),'-I'+str(local/'stub'),str(root/'tools/render_deadline.c'),
                    *[str(local/n) for n in names],str(local/'stubs.c'),'-o',str(runner)],check=True)
sd=out/'sd';sd.mkdir(exist_ok=True);(sd/'JUMPNBMP.UZE').write_bytes(rom_bytes)
with (out/'native.log').open('w') as log:
    report=json.loads(subprocess.check_output([str(runner),str(sd/'JUMPNBMP.UZE'),str(args.attempts),str(out/'attempts.csv')],cwd=sd,text=True,stderr=log))
report.update(build=build_label,
    suite=args.suite,seed=args.seed,network=args.network,footer_load=args.footer_load,chat_flow=args.chat_flow,
    allocation='opaque' if 'M18OpaqueCellMode' in symbols else 'rectangle',
    complete=True,
    boot_edge_cache_checked='JnbBuildEdgeCache' in symbols,
    passed=report['late']==0 and report['invalid_load_attempts']==0 and report['network_pump_blocked_rasters']==0,
    rom_sha256=hashlib.sha256(rom_bytes).hexdigest(),
    hook_byte_addresses=pcs,
    fixture='Four full 16x16 material sprites, each non-aligned on both world axes and using nine distinct RAM tiles; 36 total required on every attempt, no overflow allowed. Four separated vertical/horizontal/grid/left-edge layouts; 49 alignment pairs, nine source frames, mirrored sprites; camera sweeps 113x25 positions with the complete spring visible. Every attempt changes coarse camera, spring frame and all four HUD scores, and requests spring SFX with normal music/ring-buffer service. 64 warmup attempts, 4 MiB SPI RAM. Synthetic rendering input only; physics/network throughput is outside the measured interval.',
    metric='On time iff the production loading guard is cleared before the first subsequent sub_video_mode_rcproam entry. Timing uses emulated AVR cycles from the main-loop guard store through its clear, including service, descriptor preparation, commit, final audio fill and interrupt time. A late attempt is counted once; blocked raster entries are counted separately. No color/visibility metric.',
    scope='Adversarial maximum tile/update load; reports the worst measured case in this sweep, not an exhaustive proof over every possible game state.')
if args.suite=='search':
    report['fixture']='Four full 16x16 production rabbit sprites, 36 distinct RAM tiles on every attempt, no overflow. Full camera range 0..112 x 0..96, independent nonzero world alignment, per-rabbit production image and horizontal direction. Seeded left-edge, vertically separated, foreground-biased and random disjoint tile footprints. Every attempt invalidates the camera cache, changes the spring pointer frame and all four scores, and requests SFX with music active. 64 warmup attempts, 4 MiB SPI RAM. Spring writes are forced even when the spring is outside the viewport. Physics/network throughput is outside the measured interval.'
if report['allocation']=='opaque':
    report.pop('ram_tiles_per_attempt',None)
    report['ram_tile_capacity']=36
    report['allocation_contract']='Same four sprites and disjoint 36-cell nominal rectangles as the rectangle baseline. Actual allocation must equal the independently computed union of opaque-mask destination cells. Every required cell and every allocated tile is checked, including omitted-cell detection; no foreground occlusion is used to reduce allocation.'
    report['fixture']='Opaque-cell allocation on the unchanged geometry, assets, camera, spring, scores, music and SFX fixture. '+report['fixture'].replace('36 distinct RAM tiles on every attempt','36 nominal rectangle cells per attempt, actual opaque cells independently verified').replace('36 total required on every attempt','36 nominal rectangle cells per attempt, actual opaque cells independently verified')
with (out/'attempts.csv').open() as f:
    attempts=[{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
assert len(attempts)==args.attempts
report['coverage']={
    'camera_positions':len({(r['camera_x'],r['camera_y']) for r in attempts}),
    'alignment_pairs':len({(r['world_align_x'],r['world_align_y']) for r in attempts}),
    'source_frames':len({r['image'] for r in attempts}),
    'layouts':len({r['layout'] for r in attempts}),
    'minimum_ram_tiles':min(r['ram_tiles'] for r in attempts),
    'maximum_ram_tiles':max(r['ram_tiles'] for r in attempts)}
report['coverage'].update(
    sprite_images=len({r[f'image{k}'] for r in attempts for k in range(4)}),
    sprite_directions=sorted({r[f'flip{k}'] for r in attempts for k in range(4)}),
    sprite_world_alignments=len({((r['camera_x']+r[f'x{k}'])&7,(r['camera_y']+r[f'y{k}'])&7) for r in attempts for k in range(4)}))
report['worst_case']=min(attempts,key=lambda r:r['margin_cycles'])
if args.decorations:
    report.pop('ram_tiles_per_attempt',None)
    report['decorations']=True
    report['fixture']='Optional-butterfly load sweep: two/three/four primary rabbits, aligned and unaligned cells, normal music/SFX and network service. Exact union of allocated cells and last-drawn original butterfly pixels, sparse hot heads, HUD and edge pointers checked independently. Whole-butterfly skips and rendering deadlines remain enforced.'
report['worst_case_replay']=f'python3 tools/run_render_deadline.py --suite {args.suite} --seed {args.seed} --attempts {report["worst_case"]["attempt"]} --output tests/build/deadline-replay'
if args.footer_load:
    report['fixture']+=' The visible chat page replaces score rendering. Every attempt additionally forces an inked chat row, verifies its complete 28-cell font output, unchanged other HUD rows and cached edge pointers. Hidden score-cache changes are not required.'
    report['worst_case_replay']+=' --footer-load'
if args.chat_flow:
    report['fixture']+=' A 128-byte channel-zero message is delivered in real tagged/CRC-framed READ/NEXT replies. Its SPI text is checked before all ten acknowledgements; five pages must each remain displayed for at least 180 fields. Gameplay and sprite/pixel checks continue during reception and score-strip restoration.'
    report['worst_case_replay']+=' --chat-flow'
if args.network!='off':
    assert report['network_rx_bytes']>0 and report['network_tx_bytes']>0,report
    assert report['network_pump_restore_checks']==report['network_pump_calls'],report
    # Continuous full-load chat may drain UART entirely in the guarded service.
    # The decoration fixture separately requires and audits idle-window pumping.
    if not args.footer_load and not args.chat_flow:assert report['network_pump_calls']>0,report
    assert report['network_accepted_state_updates']>0,report
    assert report['maximum_network_service_cycles']>0,report
    report['fixture']=report['fixture'].replace('Physics/network throughput is outside the measured interval.','Physics throughput is outside the measured interval; production active network service runs inside the render guard.')
    report['worst_case_replay']+=f' --network {args.network}'
    report['network_scope']='Synthetic already-established host/client session; real AVR UART polling, framing/CRC parser, service, snapshot handling, stream TX and idle pump. Native peer supplies valid 11-byte records at 57600-class configured baud with PA7 receive flow control. Connection setup, real server/network latency, packet loss, late-join admission and end-to-end physics throughput are not modeled.'
if args.profile:
    starts=sorted((v,n) for n,v in symbols.items() if v<65536 and n not in ('__data_load_start','__data_load_end'))
    addresses=[v for v,n in starts];costs={}
    with (out/'attempts.csv.profile.csv').open() as f:
        for row in csv.DictReader(f):
            pc=int(row['pc']);cycles=int(row['cycles']);i=bisect.bisect_right(addresses,pc)-1
            name=starts[i][1];costs[name]=costs.get(name,0)+cycles
    report['exclusive_profile']=[{'symbol':n,'cycles_per_attempt':c/args.attempts} for n,c in sorted(costs.items(),key=lambda p:-p[1])[:30]]
if args.bot_budget:
    if args.network=='client':
        assert report['simulation_budget']['input_calls']==report['simulation_budget']['physics_calls']==0,'Remote client should consume authoritative worlds'
    else:
        assert report['simulation_budget']['input_calls']>0 and report['simulation_budget']['physics_calls']>0
    if args.network=='off':assert report['simulation_budget']['maximum_bot_slots']==3,'Local workload must actually execute three bots'
    report['simulation_budget']['scope']='Production input traversal/bots and player-step traversal, timed separately from the renderer with actual emulated interrupts. Fixture-supplied geometry and established network traffic; not an end-to-end displayed-FPS measurement.'
cuex_source.unchanged(src,core_record);report['cuex']=core_record
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)
assert report['attempts']==args.attempts and report['invalid_load_attempts']==0,report
assert report['on_time']+report['late']==args.attempts,report
# A valid measurement with missed deadlines fails the performance gate.
raise SystemExit(0 if report['passed'] else 1)
