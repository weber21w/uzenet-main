"""Audit and archive build 151's faster respawn tinting and unchanged admission costs."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration280-build150';dest=n/'iteration281-build151'
read=lambda p:json.loads(p.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration280-verification.json')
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
assert set(changed)==set('kernel/videoMode13/joustTintCell.s tools/build_native.py'.split()),changed
for rel in ('src/egg.c','tools/native_egg_avr.S','include/joust7800_native_ram_layout.h','kernel/uzeboxCore.c','kernel/videoMode13/joustProcessSprites.s','tools/native_mode13_compositor.c','joust_native.c','tools/native_append_cells_avr.S','tests/native_spawn_append148_avr.c','tools/check_append150.py'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
assert sha(n/'kernel/videoMode13/videoMode13.c')==sha(base/'kernel/videoMode13/videoMode13.c')
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 151','NETWORK_BUILD ?= 150')==(base/'source/default/Makefile').read_text()
assert (ROOT/'tools/build_native.py').read_text().replace("type=int,default=151,help='UzeNet","type=int,default=150,help='UzeNet")==(base/'source/tools/build_native.py').read_text()
for opcode in ('push','pop'):
 assert re.findall(r'^    '+opcode+r' (r\d+)$',(ROOT/'kernel/videoMode13/joustTintCell.s').read_text(),re.M)==re.findall(r'^    '+opcode+r' (r\d+)$',(base/'source/kernel/videoMode13/joustTintCell.s').read_text(),re.M)

# Normalize exactly the three bounded edits and compare the entire helper.
tint=(ROOT/'kernel/videoMode13/joustTintCell.s').read_text()
prior=(base/'source/kernel/videoMode13/joustTintCell.s').read_text()
normalized=tint
begin=normalized.index('    /* r18 is caller-clobbered.')
end=normalized.index('    clr r17',begin)
normalized=normalized[:begin]+normalized[end:]
normalized=normalized.replace('    add r19,r18\n    andi r19,15','    add r19,r18')
begin=normalized.index('    /* X is dead after slot lookup.')
end=normalized.index('    clr r21',begin)
normalized=normalized[:begin]+normalized[end:]
begin=normalized.index('    /* One flash read supplies two pixels;')
end=normalized.index('.Ltint_cached:',begin)
old_begin=prior.index('    /* One flash read supplies a pair')
old_end=prior.index('.Ltint_cached:',old_begin)
normalized=normalized[:begin]+prior[old_begin:old_end]+normalized[end:]
normalized=normalized.replace('    mov r30,r12\n    sbrc r18,7\n    rjmp .Ltint_blend','    mov r30,r12\n    andi r30,127\n    breq .Ltint_underlay\n    sbrs r12,7\n    rjmp .Ltint_blend')
assert normalized==prior
assert (ROOT/'tests/native_tint150_avr.c').read_bytes()==(base/'source/tests/native_tint150_avr.c').read_bytes()

rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();rom_sha=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:] and image[61952:]==(n/'JOUST-DATA.bin').read_bytes()
offset=program=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+offset+address:512+offset+address+count]==r[4:4+count];program+=count
assert program==61368 and all(v==255 for v in image[512+program:61952])
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1935','RAM tiles: 62','Stack space: 177','Required stack reserve: 176'))
assert 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text() and '151' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path):return {v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(path)],text=True).splitlines() if len(v:=l.split())==3}
sym=nm(n/'JOUST78.elf');assert sym['_end']==0x80104f
# Independently verify the generated tile classifier has no aliases.
header=(n/'kernel/joust_native_asset_banks.h').read_text();body=re.search(r'JoustUzeboxTileBankRidersEggsRemap\[\][^=]*=\s*\{(.*?)\};',header,re.S)[1]
remap=[int(x,0) for x in re.findall(r'0x[\da-fA-F]+|\b\d+\b',body)]
assert remap[56:59]==[11,12,13] and [(i,v) for i,v in enumerate(remap) if v in (11,12,13)]==[(56,11),(57,12),(58,13)]
def get(mem,s,name,count):return bytes(mem[((s[name]&4095)+i)&4095] for i in range(count))
def fixture(path,prefix,counter,count,width=2):
 s=nm(path);mem=path.with_suffix('.sram').read_bytes();assert len(mem)==4096
 assert get(mem,s,prefix+'_result',1)==b'\xa5' and get(mem,s,prefix+'_error',1)==b'\0'
 assert int.from_bytes(get(mem,s,counter,width),'little')==count;return s,mem
units={}
for mode in ('normal','clipped'):
 folder=n/('tint151-'+mode);units[mode]=read(folder/'result.json');assert units[mode]['cases']==30720 and units[mode]['mismatches']==0
 assert units[mode]['budget_per_case_verified'] and units[mode]['minimum_cycle_margin']>=1429
 assert units[mode]['cycles']['asm_max']<old['units'][mode]['cycles']['asm_max']
 assert units[mode]['cycles']['asm']<old['units'][mode]['cycles']['asm']
 s,mem=fixture(folder/'tint_cell_check.elf','tint','tint_case',30720)
 assert get(mem,s,'pixels',272)==get(mem,s,'expected',272)
 assert get(mem,s,'pixels',8)==get(mem,s,'pixels',272)[-8:]==b'\xa6'*8
 assert int.from_bytes(get(mem,s,'tint_min_margin',2),'little')==units[mode]['minimum_cycle_margin']
units['append']=old['units']['append'];assert units['append']['cases']==130217
s,mem=fixture(base/'append_cells_check.elf','append','append_case',130217,4)
assert get(mem,s,'arena',168)==get(mem,s,'arena',336)[168:]
def admission(path):
 t=path.read_text();v=re.search(r'admission detail: total_birds=(\d+) time_room=(\d+) time_plan=(\d+) max_work=(\d+)',t)
 assert v and 'bad_sync_frames=0 compositor_overruns=0' in t
 return dict(zip(('bird_appearances','room_stops','budget_stops','maximum_work'),map(int,v.groups())))
comparison={}
for name in ('spawn','respawn'):
 baseline=base/'video'/(name+'_video_check.txt')
 comparison[name]=dict(baseline150=admission(baseline),current151=admission(n/(name+'_video_check.txt')))
 q=comparison[name];assert q['current151']==q['baseline150'] and q['current151']['room_stops']==q['baseline150']['room_stops']==0
assert comparison['respawn']['baseline150']['bird_appearances']==2692
assert comparison['spawn']['baseline150']['bird_appearances']==493
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn respawn menu priority score title attract'.split();metrics=[]
for folder,backend,names,log in ((n,'spi',cases,Path('/tmp/joust151-video.log')),(Path('/tmp/joust151-synth'),'synth',['maxpool','spawn','respawn'],Path('/tmp/joust151-synth.log'))):
 text=log.read_text();assert '62 additional sprite cells; all slots 0..61 referenced' in text and 'spawn feet layering: 6 pixels visible, 32 covered by scenery' in text
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text();assert all(x in t for x in ('bad_sync_frames=0 compositor_overruns=0','pace_misses=0','logic-field image-hold failures=0'))
  assert name+' source-sprite reference: 0 mismatches' in text
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1])))
composition_comparison={}
for name in ('spawn','respawn'):
 prior_metric=next(m for m in old['metrics'] if m['scene']==name and m['backend']=='spi')
 current_metric=next(m for m in metrics if m['scene']==name and m['backend']=='spi')
 assert current_metric['compositor']<prior_metric['compositor']
 composition_comparison[name]=dict(baseline150=prior_metric['compositor'],current151=current_metric['compositor'])
assert sum(m['fields'] for m in metrics)==11120 and min(m['guard'] for m in metrics)>=16
paired=read(n/'room151/result.json');parity=read(n/'tint151-parity/result.json');attract=read(n/'attract151/result.json');audio=read(n/'audio151/result.json');no_spi=read(n/'audio151-no-spi/result.json')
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
assert Path('/tmp/joust151-offline/JOUST78.elf').exists() and '62 RAM tiles' in Path('/tmp/joust151-offline.log').read_text()
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain') and git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert not dest.exists();dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'spawn_preview.png',n/'maxpool_preview.png',n/'packrom.log',n/'gameinfo.properties',n/'JOUST-DATA.bin'):copy(path,path.name)
for name in ('video','parity','room','audio','no-spi','attract','synth','offline','build','tint-normal','tint-clipped'):
 copy(Path('/tmp/joust151-'+name+'.log'),name+'.log')
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration280-verification.json','baseline150-verification.json')
for folder in ('tint151-normal','tint151-clipped'):
 for path in (n/folder).iterdir():
  if path.is_file():copy(path,Path(folder)/path.name)
for stem in ('append_cells_check',):
 for suffix in ('.elf','.hex','.sram'):copy(base/(stem+suffix),stem+suffix)
for pattern in ('append_cells_*.inc','append_cells_*.c','append_cells_*.S','append150-assembly.json'):
 for path in base.glob(pattern):copy(path,path.name)
for folder in ('room151','tint151-parity','attract151','audio151','audio151-no-spi'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'tint151-parity/states.bin','parity-input-states.bin')
for path in (n/'kernel').rglob('*'):
 if path.is_file():copy(path,Path('kernel')/path.relative_to(n/'kernel'))
for name in cases:copy(n/(name+'_video_check.txt'),Path('video')/(name+'_video_check.txt'))
for name in ('maxpool','spawn','respawn'):copy(Path('/tmp/joust151-synth')/(name+'_video_check.txt'),'synth-'+name+'-video.txt')
extra={ROOT/'kernel/videoMode13/videoMode13.c',ROOT/'kernel/uzeboxVideoEngine.c',ROOT/'AGENTS.md',ROOT/'HANDOFF.md',ROOT/'README.md',ROOT/'default/Makefile',ROOT/'tools/check_native_video.py',ROOT/'tests/native_video_headless.c',ROOT/'tests/native_blit_test.c',ROOT/'docs/iteration_281_tint_loop_cycles.md',*ROOT.glob('tools/*151*.py'),ROOT/'tools/check_append150.py',ROOT/'tools/check_spawn_tint148.py',ROOT/'tools/check_spawn_append148.py',ROOT/'tests/native_tint150_avr.c',ROOT/'tests/native_spawn_append148_avr.c',ROOT/'tests/native_spawn_tint148_avr.c'}
# Preserve the executed harnesses and their local imports with this build.
extra.update(ROOT/'tools'/name for name in ('check_joust_room.py','check_joust_attract.py','check_audio_runtime.py','check_packed_state_parity.py','controller8.py','emulator_api.py','stack_probe.py','joust_ram_layout.py','rip_7800_gfx.py'))
extra.add(ROOT/'tests/port_parity.c')
for path in sorted(set(inputs)|extra):copy(path,Path('source')/path.relative_to(ROOT))
copy(ROOT/'default/audio-complete/JOUST.SFX','audio/JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=151,published=False,rom_sha256=rom_sha,program_bytes=program,flash_free=61440-program,ram_tiles=62,fixed_sram=1935,stack_available=177,required_stack_reserve=176,required_test_guard=16,game_state_bytes=972,room_payload_bytes=975,room_wire_bytes=976,room_chunks=61,room_padding_bytes=1,peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),emulator=old['emulator'],baseline150_archive_verified=True,source_provenance_verified=True,changed_production_inputs=changed,private_kernel_changed_files=['videoMode13/joustTintCell.s'],shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,beginner_egg_behavior_unchanged=True,gameplay_unchanged=True,admission_comparison=comparison,composition_comparison=composition_comparison,uniform_tint_work=12,underlay_work=20,row_pointer_cache=True,source_byte_pair_cache=True,source_byte_cursor=True,uniform_mode_cached=True,append_fixture_reused_from_build150=True,spawn_feet_visible_pixels=6,spawn_feet_covered_pixels=32,spawn_feet_scenery_priority=True,spawn_tints_preserved=True,units=units,paired=paired,native_parity=parity,attract=attract,audio=audio,no_spi_audio=no_spi,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,packrom_dependency=True,single_uze=True,offline_build_passed=True,score_service_limitation=limit,hardware_tested=False,live_tls_current_build_not_retested=True)
assert report['peak_stack']==145 and report['minimum_untouched_stack']==32
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration281-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ('rom_sha256','program_bytes','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
