"""Audit and archive build 152's faster and smaller normal sprite blend."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration281-build151';dest=n/'iteration282-build152'
read=lambda p:json.loads(p.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration281-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
def provenance(source,baseline):
 block=source[source.index('        inputs=[ROOT/'):source.index('        for source in inputs:')]
 ctx=dict(ROOT=ROOT,args=SimpleNamespace(kernel=ROOT/'kernel',uzenet_firmware=ROOT/'firmware-client'));exec(textwrap.dedent(block),ctx)
 inputs=ctx['inputs']
 if baseline:inputs=[p for p in inputs if (base/'source'/p.relative_to(ROOT)).exists()]
 h=hashlib.sha256(b'Joust v1 development source provenance\0')
 for path in inputs:h.update((base/'source'/path.relative_to(ROOT) if baseline else path).read_bytes().replace(b'\r\n',b'\n'))
 h.update((ROOT/'default/audio-complete/JOUST.SFX').read_bytes());h.update(str((184,38)).encode());return h.hexdigest(),inputs
assert provenance((base/'source/tools/build_native.py').read_text(),True)[0]==(base/'network-source-sha256.txt').read_text().strip()
digest,inputs=provenance((ROOT/'tools/build_native.py').read_text(),False);assert digest==(n/'network-source-sha256.txt').read_text().strip()
changed=[str(p.relative_to(ROOT)) for p in inputs if not (base/'source'/p.relative_to(ROOT)).exists() or p.read_bytes()!=(base/'source'/p.relative_to(ROOT)).read_bytes()]
assert set(changed)==set('kernel/videoMode13/joustNormalCell.s tools/build_native.py'.split()),changed
for rel in ('src/egg.c','tools/native_egg_avr.S','include/joust7800_native_ram_layout.h','kernel/uzeboxCore.c','kernel/videoMode13/joustProcessSprites.s','tools/native_mode13_compositor.c','joust_native.c','tools/native_append_cells_avr.S','kernel/videoMode13/joustTintCell.s','tools/native_mode13_blit.c','tests/native_spawn_append148_avr.c','tools/check_append150.py'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
assert sha(n/'kernel/videoMode13/videoMode13.c')==sha(base/'kernel/videoMode13/videoMode13.c')
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 152','NETWORK_BUILD ?= 151')==(base/'source/default/Makefile').read_text()
assert (ROOT/'tools/build_native.py').read_text().replace("type=int,default=152,help='UzeNet","type=int,default=151,help='UzeNet")==(base/'source/tools/build_native.py').read_text()
for opcode in ('push','pop'):
 assert re.findall(r'^    '+opcode+r' (r\d+)$',(ROOT/'kernel/videoMode13/joustNormalCell.s').read_text(),re.M)==re.findall(r'^    '+opcode+r' (r\d+)$',(base/'source/kernel/videoMode13/joustNormalCell.s').read_text(),re.M)

# All production helper text is identical except the equivalent nibble test.
normal=(ROOT/'kernel/videoMode13/joustNormalCell.s').read_text()
prior=(base/'source/kernel/videoMode13/joustNormalCell.s').read_text()
old_check='    mov r30,r18\n    andi r30,240\n    cpi r30,240\n    brne 73f'
new_check='    /* After excluding a transparent low nibble, the high nibble is opaque\n     * exactly when the unsigned packed byte is below 0xf0. */\n    cpi r18,240\n    brlo 73f'
assert prior.count(old_check)==normal.count(new_check)==1
assert normal.replace(new_check,old_check)==prior

rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();rom_sha=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:] and image[61952:]==(n/'JOUST-DATA.bin').read_bytes()
offset=program=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+offset+address:512+offset+address+count]==r[4:4+count];program+=count
assert program==61344 and all(v==255 for v in image[512+program:61952])
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1935','RAM tiles: 62','Stack space: 177','Required stack reserve: 176'))
assert 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text() and '152' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path):return {v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(path)],text=True).splitlines() if len(v:=l.split())==3}
sym=nm(n/'JOUST78.elf');assert sym['_end']==0x80104f
def sizes(path):return {v[3]:int(v[1],16) for line in subprocess.check_output(['avr-nm','-S',str(path)],text=True).splitlines() if len(v:=line.split())==4}
assert sizes(base/'JOUST78.elf')['JoustNormalCell']-sizes(n/'JOUST78.elf')['JoustNormalCell']==24
assert old['program_bytes']-program==24

# Independently verify the generated tile classifier has no aliases.
header=(n/'kernel/joust_native_asset_banks.h').read_text();body=re.search(r'JoustUzeboxTileBankRidersEggsRemap\[\][^=]*=\s*\{(.*?)\};',header,re.S)[1]
remap=[int(x,0) for x in re.findall(r'0x[\da-fA-F]+|\b\d+\b',body)]
assert remap[56:59]==[11,12,13] and [(i,v) for i,v in enumerate(remap) if v in (11,12,13)]==[(56,11),(57,12),(58,13)]
def get(mem,s,name,count):return bytes(mem[((s[name]&4095)+i)&4095] for i in range(count))
def fixture(path,prefix,counter,count,width=2):
 s=nm(path);mem=path.with_suffix('.sram').read_bytes();assert len(mem)==4096
 assert get(mem,s,prefix+'_result',1)==b'\xa5' and get(mem,s,prefix+'_error',1)==b'\0'
 assert int.from_bytes(get(mem,s,counter,width),'little')==count;return s,mem
units={name:read(n/folder/'result.json') for name,folder in [('normal_cell','normal152'),('normal_baseline151','normal152-baseline151'),('blend','blend152')]}
for name,folder in [('normal_cell','normal152'),('normal_baseline151','normal152-baseline151')]:
 q=units[name];assert q['cases']==40960 and q['mismatches']==0
 sy,mem=fixture(n/folder/'normal_cell_check.elf','normal','normal_case',40960)
 assert get(mem,sy,'pixels',272)==get(mem,sy,'expected',272)
 assert get(mem,sy,'pixels',8)==get(mem,sy,'pixels',272)[-8:]==b'\xa6'*8
assert units['normal_cell']['cycles']['asm_max']<units['normal_baseline151']['cycles']['asm_max']
assert units['normal_cell']['cycles']['asm']<units['normal_baseline151']['cycles']['asm']
assert units['normal_cell']['cycles']['c']==units['normal_baseline151']['cycles']['c']
q=units['blend'];assert q['cases']==65536 and q['mismatches']==0
sy,mem=fixture(n/'blend152/blend.elf','blend','blend_case',65536,4)
assert get(mem,sy,'arena',8)==get(mem,sy,'arena',17)[-8:]==b'\xa6'*8
assert q['cycles']['asm_max']==43 and q['cycles']['c_max']==45
assert q['cycles']['c']-q['cycles']['asm']==122880
units['append']=old['units']['append'];assert units['append']['cases']==130217
sy,mem=fixture(base/'append_cells_check.elf','append','append_case',130217,4)
assert get(mem,sy,'arena',168)==get(mem,sy,'arena',336)[168:]
def admission(path):
 t=path.read_text();v=re.search(r'admission detail: total_birds=(\d+) time_room=(\d+) time_plan=(\d+) max_work=(\d+)',t)
 assert v and 'bad_sync_frames=0 compositor_overruns=0' in t
 return dict(zip(('bird_appearances','room_stops','budget_stops','maximum_work'),map(int,v.groups())))
comparison={}
for name in ('spawn','respawn'):
 baseline=base/'video'/(name+'_video_check.txt')
 comparison[name]=dict(baseline151=admission(baseline),current152=admission(n/(name+'_video_check.txt')))
 q=comparison[name];assert q['current152']==q['baseline151'] and q['current152']['room_stops']==q['baseline151']['room_stops']==0
assert comparison['respawn']['baseline151']['bird_appearances']==2692
assert comparison['spawn']['baseline151']['bird_appearances']==493
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn respawn menu priority score title attract'.split();metrics=[]
for folder,backend,names,log in ((n,'spi',cases,Path('/tmp/joust152-video.log')),(Path('/tmp/joust152-synth'),'synth',['maxpool','spawn','respawn'],Path('/tmp/joust152-synth.log'))):
 text=log.read_text();assert '62 additional sprite cells; all slots 0..61 referenced' in text and 'spawn feet layering: 6 pixels visible, 32 covered by scenery' in text
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text();assert all(x in t for x in ('bad_sync_frames=0 compositor_overruns=0','pace_misses=0','logic-field image-hold failures=0'))
  assert name+' source-sprite reference: 0 mismatches' in text
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1])))
composition_comparison={}
for name in ('spawn','respawn','battle'):
 prior_metric=next(m for m in old['metrics'] if m['scene']==name and m['backend']=='spi')
 current_metric=next(m for m in metrics if m['scene']==name and m['backend']=='spi')
 assert current_metric['compositor']<prior_metric['compositor']
 composition_comparison[name]=dict(baseline151=prior_metric['compositor'],current152=current_metric['compositor'])
assert sum(m['fields'] for m in metrics)==11120 and min(m['guard'] for m in metrics)>=16
paired=read(n/'room152/result.json');parity=read(n/'normal152-parity/result.json');attract=read(n/'attract152/result.json');audio=read(n/'audio152/result.json');no_spi=read(n/'audio152-no-spi/result.json')
assert paired['rom_sha256']==parity['rom_sha256']==attract['rom_sha256']==rom_sha
assert paired['matched_states']==138 and paired['steps']==[178,178] and paired['uart_errors']==0 and paired['host_progress_preserved'] and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu']
assert all(all(x) for x in paired['both_seat_reentry']) and all(paired['quit']) and all(paired['prediction_moving_steps'])
assert parity['updates']==384 and parity['mismatches']==0 and parity['baseline_ram_bytes']==parity['current_ram_bytes']==972 and parity['full_surviving_physical_game_ram_compared']
assert attract['two_ai_players'] and attract['wave']==20 and attract['normal_game_starts_wave1'] and attract['sd_untouched'] and attract['eeprom_untouched']
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert all(no_spi[k]['audio_enabled'] and no_spi[k]['fallback_game_started'] for k in ('True','False'))
probes=[attract,*paired['stack_probes'],*parity['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False']]
for q in probes:assert q['stack_guard']==16 and q['stack_available']==177 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==177
assert Path('/tmp/joust152-offline/JOUST78.elf').exists() and '62 RAM tiles' in Path('/tmp/joust152-offline.log').read_text()
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain') and git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert not dest.exists();dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'spawn_preview.png',n/'maxpool_preview.png',n/'packrom.log',n/'gameinfo.properties',n/'JOUST-DATA.bin'):copy(path,path.name)
for name in ('video','parity','room','audio','no-spi','attract','synth','offline','build','normal','normal-baseline','blend'):
 copy(Path('/tmp/joust152-'+name+'.log'),name+'.log')
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration281-verification.json','baseline151-verification.json')
for folder in ('normal152','normal152-baseline151','blend152'):
 for path in (n/folder).iterdir():
  if path.is_file():copy(path,Path(folder)/path.name)
for stem in ('append_cells_check',):
 for suffix in ('.elf','.hex','.sram'):copy(base/(stem+suffix),stem+suffix)
for pattern in ('append_cells_*.inc','append_cells_*.c','append_cells_*.S','append150-assembly.json'):
 for path in base.glob(pattern):copy(path,path.name)
for folder in ('room152','normal152-parity','attract152','audio152','audio152-no-spi'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'normal152-parity/states.bin','parity-input-states.bin')
for path in (n/'kernel').rglob('*'):
 if path.is_file():copy(path,Path('kernel')/path.relative_to(n/'kernel'))
for name in cases:copy(n/(name+'_video_check.txt'),Path('video')/(name+'_video_check.txt'))
for name in ('maxpool','spawn','respawn'):copy(Path('/tmp/joust152-synth')/(name+'_video_check.txt'),'synth-'+name+'-video.txt')
extra={ROOT/'kernel/videoMode13/videoMode13.c',ROOT/'kernel/uzeboxVideoEngine.c',ROOT/'AGENTS.md',ROOT/'HANDOFF.md',ROOT/'README.md',ROOT/'default/Makefile',ROOT/'tools/check_native_video.py',ROOT/'tests/native_video_headless.c',ROOT/'tests/native_blit_test.c',ROOT/'docs/iteration_282_normal_blend_cycles.md',*ROOT.glob('tools/*152*.py'),ROOT/'tools/check_append150.py',ROOT/'tools/check_spawn_tint148.py',ROOT/'tools/check_spawn_append148.py',ROOT/'tests/native_normal_cell_avr.c',ROOT/'tests/native_blend152_avr.c',ROOT/'tests/native_spawn_append148_avr.c',ROOT/'tests/native_spawn_tint148_avr.c'}
# Preserve the executed harnesses and their local imports with this build.
extra.update(ROOT/'tools'/name for name in ('check_joust_room.py','check_joust_attract.py','check_audio_runtime.py','check_packed_state_parity.py','controller8.py','emulator_api.py','stack_probe.py','joust_ram_layout.py','rip_7800_gfx.py'))
extra.add(ROOT/'tests/port_parity.c')
for path in sorted(set(inputs)|extra):copy(path,Path('source')/path.relative_to(ROOT))
copy(ROOT/'default/audio-complete/JOUST.SFX','audio/JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=152,published=False,rom_sha256=rom_sha,program_bytes=program,flash_free=61440-program,ram_tiles=62,fixed_sram=1935,stack_available=177,required_stack_reserve=176,required_test_guard=16,game_state_bytes=972,room_payload_bytes=975,room_wire_bytes=976,room_chunks=61,room_padding_bytes=1,peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),emulator=old['emulator'],baseline151_archive_verified=True,source_provenance_verified=True,changed_production_inputs=changed,private_kernel_changed_files=['videoMode13/joustNormalCell.s'],shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,beginner_egg_behavior_unchanged=True,gameplay_unchanged=True,admission_comparison=comparison,composition_comparison=composition_comparison,uniform_tint_work=12,underlay_work=20,normal_blend_unsigned_comparison=True,flash_saved=24,affected_pair_cycles_saved=2,tint_implementation_unchanged=True,append_fixture_reused_from_build150_via151=True,spawn_feet_visible_pixels=6,spawn_feet_covered_pixels=32,spawn_feet_scenery_priority=True,spawn_tints_preserved=True,units=units,paired=paired,native_parity=parity,attract=attract,audio=audio,no_spi_audio=no_spi,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,packrom_dependency=True,single_uze=True,offline_build_passed=True,score_service_limitation=limit,hardware_tested=False,live_tls_current_build_not_retested=True)
assert report['peak_stack']==145 and report['minimum_untouched_stack']==32
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration282-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ('rom_sha256','program_bytes','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
