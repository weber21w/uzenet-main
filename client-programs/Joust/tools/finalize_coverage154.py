"""Audit and archive build 154's leaner coverage wrapper and preserved full-x handoff."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration283-build153';dest=n/'iteration284-build154'
read=lambda p:json.loads(p.read_text());sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration283-verification.json')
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
assert set(changed)==set('tools/native_sprite_coverage_avr.S tools/native_partition_coverage_avr.S tools/build_native.py'.split()),changed
for rel in ('src/egg.c','tools/native_egg_avr.S','include/joust7800_native_ram_layout.h','kernel/uzeboxCore.c','kernel/videoMode13/joustProcessSprites.s','tools/native_mode13_compositor.c','joust_native.c','tools/native_append_cells_avr.S','kernel/videoMode13/joustTintCell.s','tools/native_mode13_blit.c','tests/native_spawn_append148_avr.c','tools/check_append150.py','kernel/videoMode13/joustNormalCell.s'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
assert sha(n/'kernel/videoMode13/videoMode13.c')==sha(base/'kernel/videoMode13/videoMode13.c')
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 154','NETWORK_BUILD ?= 153')==(base/'source/default/Makefile').read_text()
assert (ROOT/'tools/build_native.py').read_text().replace("type=int,default=154,help='UzeNet","type=int,default=153,help='UzeNet")==(base/'source/tools/build_native.py').read_text()
# Only the wrapper's coordinate handoff/address calculation and leaf masking change.
wrapper=(ROOT/'tools/native_sprite_coverage_avr.S').read_text()
prior=(base/'source/tools/native_sprite_coverage_avr.S').read_text()
normalized=wrapper.replace(' * JoustPartitionCoverage masks r22 to dx internally and preserves full x,\n * plus r23 (y). Thus clipping needs no callee-saved coordinate register.', ' * JoustPartitionCoverage deliberately preserves r23 (y) and r22.')
normalized=normalized.replace('JoustSpriteCoverage:\n','JoustSpriteCoverage:\n push r17\n mov r17,r20\n')
normalized=normalized.replace(' clr r25\n lsl r24\n rol r25\n add r24,r26\n adc r25,r27',' ldi r19,2\n mul r24,r19\n movw r24,r26\n add r24,r0\n adc r25,r1\n clr r1')
normalized=normalized.replace(' mov r22,r20\n clr r20',' mov r22,r20\n andi r22,7\n clr r20')
normalized=normalized.replace(' call JoustPartitionCoverage\n',' call JoustPartitionCoverage\n mov r22,r17\n')
normalized=normalized.replace('1: cpi r22,31','1: cpi r17,248').replace('.Lcoverage_done:\n ret','.Lcoverage_done:\n pop r17\n ret')
assert normalized==prior and not re.search(r'\br17\b',wrapper)
part=(ROOT/'tools/native_partition_coverage_avr.S').read_text()
prior=(base/'source/tools/native_partition_coverage_avr.S').read_text()
normalized=part.replace('/* Preserve full x in r22; only its low three bits select alignment.\n     * Any nonzero flip selects the left-shifted masks. */','/* dx is 0..7. Any nonzero flip selects the left-shifted masks. */').replace('    mov r30,r22\n    andi r30,7','    mov r30,r22')
assert normalized==prior
assert (ROOT/'tools/check_append154.py').read_text().replace('append154-assembly','append150-assembly')==(base/'source/tools/check_append150.py').read_text()
for pattern in ('append_cells_*.inc','append_cells_*.c','append_cells_*.S'):
 for path in n.glob(pattern):
  if path.name=='append_cells_coverage.S':assert path.read_text()==wrapper.replace('JoustSpriteCoverage','RealSpriteCoverage')
  else:assert sha(path)==sha(base/path.name),path.name
reference=(ROOT/'tests/native_render_helpers_avr.c').read_text()
reference=reference[reference.index('static __attribute__((noinline)) u8 reference_coverage'):reference.index('static u8 zero_register')]
assert reference in (ROOT/'tests/native_coverage154_avr.c').read_text()

rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();rom_sha=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:] and image[61952:]==(n/'JOUST-DATA.bin').read_bytes()
offset=program=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+offset+address:512+offset+address+count]==r[4:4+count];program+=count
assert program==61326 and all(v==255 for v in image[512+program:61952])
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1935','RAM tiles: 62','Stack space: 177','Required stack reserve: 176'))
assert 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text() and '154' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path):return {v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(path)],text=True).splitlines() if len(v:=l.split())==3}
sym=nm(n/'JOUST78.elf');assert sym['_end']==0x80104f
def sizes(path):return {v[3]:int(v[1],16) for line in subprocess.check_output(['avr-nm','-S',str(path)],text=True).splitlines() if len(v:=line.split())==4}
assert sizes(base/'JOUST78.elf')['JoustSpriteCoverage']-sizes(n/'JOUST78.elf')['JoustSpriteCoverage']==12
assert sizes(n/'JOUST78.elf')['JoustPartitionCoverage']-sizes(base/'JOUST78.elf')['JoustPartitionCoverage']==2
assert sizes(n/'JOUST78.elf')['JoustLeftMasks']==16
assert old['program_bytes']-program==10
# Independently verify the generated tile classifier has no aliases.
header=(n/'kernel/joust_native_asset_banks.h').read_text();body=re.search(r'JoustUzeboxTileBankRidersEggsRemap\[\][^=]*=\s*\{(.*?)\};',header,re.S)[1]
remap=[int(x,0) for x in re.findall(r'0x[\da-fA-F]+|\b\d+\b',body)]
assert remap[56:59]==[11,12,13] and [(i,v) for i,v in enumerate(remap) if v in (11,12,13)]==[(56,11),(57,12),(58,13)]
def get(mem,s,name,count):return bytes(mem[((s[name]&4095)+i)&4095] for i in range(count))
def fixture(path,prefix,counter,count,width=2):
 s=nm(path);mem=path.with_suffix('.sram').read_bytes();assert len(mem)==4096
 assert get(mem,s,prefix+'_result',1)==b'\xa5' and get(mem,s,prefix+'_error',1)==b'\0'
 assert int.from_bytes(get(mem,s,counter,width),'little')==count;return s,mem
units={name:read(n/folder/'result.json') for name,folder in [('coverage','coverage154'),('coverage_baseline153','coverage154-baseline153'),('partition','partition154')]}
for name,folder in [('coverage','coverage154'),('coverage_baseline153','coverage154-baseline153')]:
 q=units[name];assert q['cases']==107456 and q['mismatches']==0
 sy,mem=fixture(n/folder/'coverage.elf','coverage','coverage_case',107456,4)
assert units['coverage']['cycles']['asm_max']==135 and units['coverage_baseline153']['cycles']['asm_max']==143
assert units['coverage_baseline153']['cycles']['asm']-units['coverage']['cycles']['asm']==107456*8
assert units['coverage']['cycles']['c']==units['coverage_baseline153']['cycles']['c']
q=units['partition'];assert q['cases']==121600 and q['mismatches']==0 and q['zero_register_preserved']
sy=nm(n/'partition154/partition.elf');mem=(n/'partition154/partition.sram').read_bytes()
assert get(mem,sy,'critical_result',1)==b'\xa5' and int.from_bytes(get(mem,sy,'critical_cases',4),'little')==121600
assert int.from_bytes(get(mem,sy,'partition_max',2),'little')==q['maximum_call_cycles']==49
assert q['cycles']['partition']-old['units']['partition']['cycles']['partition']==121600
units['append']=read(n/'append154-assembly.json');assert units['append']['cases']==130217
sy,mem=fixture(n/'append_cells_check.elf','append','append_case',130217,4)
assert get(mem,sy,'arena',168)==get(mem,sy,'arena',336)[168:]
assert units['append']['cycles']['asm_max']==1723 and old['units']['append']['cycles']['asm_max']==1755
def admission(path):
 t=path.read_text();v=re.search(r'admission detail: total_birds=(\d+) time_room=(\d+) time_plan=(\d+) max_work=(\d+)',t)
 assert v and 'bad_sync_frames=0 compositor_overruns=0' in t
 return dict(zip(('bird_appearances','room_stops','budget_stops','maximum_work'),map(int,v.groups())))
comparison={}
for name in ('spawn','respawn'):
 baseline=base/'video'/(name+'_video_check.txt')
 comparison[name]=dict(baseline153=admission(baseline),current154=admission(n/(name+'_video_check.txt')))
 q=comparison[name];assert q['current154']==q['baseline153'] and q['current154']['room_stops']==q['baseline153']['room_stops']==0
assert comparison['respawn']['baseline153']['bird_appearances']==2692
assert comparison['spawn']['baseline153']['bird_appearances']==493
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn respawn menu priority score title attract'.split();metrics=[]
for folder,backend,names,log in ((n,'spi',cases,Path('/tmp/joust154-video.log')),(Path('/tmp/joust154-synth'),'synth',['maxpool','spawn','respawn'],Path('/tmp/joust154-synth.log'))):
 text=log.read_text();assert '62 additional sprite cells; all slots 0..61 referenced' in text and 'spawn feet layering: 6 pixels visible, 32 covered by scenery' in text
 for name in names:
  t=(folder/(name+'_video_check.txt')).read_text();assert all(x in t for x in ('bad_sync_frames=0 compositor_overruns=0','pace_misses=0','logic-field image-hold failures=0'))
  assert name+' source-sprite reference: 0 mismatches' in text
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',t)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',t)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',t)[1]),stack=int(re.search(r'stack high-water=(\d+)',t)[1]),guard=int(re.search(r'untouched_guard=(\d+)',t)[1])))
composition_comparison={};preparation_comparison={}
for name in ('spawn','respawn','battle'):
 prior_metric=next(m for m in old['metrics'] if m['scene']==name and m['backend']=='spi')
 current_metric=next(m for m in metrics if m['scene']==name and m['backend']=='spi')
 assert current_metric['compositor']<prior_metric['compositor']
 composition_comparison[name]=dict(baseline153=prior_metric['compositor'],current154=current_metric['compositor'])
 assert current_metric['prepare']<prior_metric['prepare']
 preparation_comparison[name]=dict(baseline153=prior_metric['prepare'],current154=current_metric['prepare'])
assert sum(m['fields'] for m in metrics)==11120 and min(m['guard'] for m in metrics)>=16
paired=read(n/'room154/result.json');parity=read(n/'coverage154-parity/result.json');attract=read(n/'attract154/result.json');audio=read(n/'audio154/result.json');no_spi=read(n/'audio154-no-spi/result.json')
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
assert Path('/tmp/joust154-offline/JOUST78.elf').exists() and '62 RAM tiles' in Path('/tmp/joust154-offline.log').read_text()
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain') and git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert not dest.exists();dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'spawn_preview.png',n/'maxpool_preview.png',n/'packrom.log',n/'gameinfo.properties',n/'JOUST-DATA.bin'):copy(path,path.name)
for name in ('video','parity','room','audio','no-spi','attract','synth','offline','build','coverage','coverage-baseline','partition','append'):
 copy(Path('/tmp/joust154-'+name+'.log'),name+'.log')
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration283-verification.json','baseline153-verification.json')
for folder in ('coverage154','coverage154-baseline153','partition154'):
 for path in (n/folder).iterdir():
  if path.is_file():copy(path,Path(folder)/path.name)
for stem in ('append_cells_check',):
 for suffix in ('.elf','.hex','.sram'):copy(n/(stem+suffix),stem+suffix)
for pattern in ('append_cells_*.inc','append_cells_*.c','append_cells_*.S','append154-assembly.json'):
 for path in n.glob(pattern):copy(path,path.name)
for folder in ('room154','coverage154-parity','attract154','audio154','audio154-no-spi'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'coverage154-parity/states.bin','parity-input-states.bin')
for path in (n/'kernel').rglob('*'):
 if path.is_file():copy(path,Path('kernel')/path.relative_to(n/'kernel'))
for name in cases:copy(n/(name+'_video_check.txt'),Path('video')/(name+'_video_check.txt'))
for name in ('maxpool','spawn','respawn'):copy(Path('/tmp/joust154-synth')/(name+'_video_check.txt'),'synth-'+name+'-video.txt')
extra={ROOT/'kernel/videoMode13/videoMode13.c',ROOT/'kernel/uzeboxVideoEngine.c',ROOT/'AGENTS.md',ROOT/'HANDOFF.md',ROOT/'README.md',ROOT/'default/Makefile',ROOT/'tools/check_native_video.py',ROOT/'tests/native_video_headless.c',ROOT/'tests/native_blit_test.c',ROOT/'docs/iteration_284_coverage_handoff.md',*ROOT.glob('tools/*154*.py'),ROOT/'tools/check_append150.py',ROOT/'tools/check_spawn_tint148.py',ROOT/'tools/check_spawn_append148.py',ROOT/'tests/native_coverage154_avr.c',ROOT/'tests/native_render_helpers_avr.c',ROOT/'tests/native_partition153_avr.c',ROOT/'tests/native_partition_coverage_avr.c',ROOT/'tools/check_normal_cell_assembly.py',ROOT/'tests/native_spawn_append148_avr.c',ROOT/'tests/native_spawn_tint148_avr.c'}
# Preserve the executed harnesses and their local imports with this build.
extra.update(ROOT/'tools'/name for name in ('check_joust_room.py','check_joust_attract.py','check_audio_runtime.py','check_packed_state_parity.py','controller8.py','emulator_api.py','stack_probe.py','joust_ram_layout.py','rip_7800_gfx.py'))
extra.add(ROOT/'tests/port_parity.c')
for path in sorted(set(inputs)|extra):copy(path,Path('source')/path.relative_to(ROOT))
copy(ROOT/'default/audio-complete/JOUST.SFX','audio/JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=154,published=False,rom_sha256=rom_sha,program_bytes=program,flash_free=61440-program,ram_tiles=62,fixed_sram=1935,stack_available=177,required_stack_reserve=176,required_test_guard=16,game_state_bytes=972,room_payload_bytes=975,room_wire_bytes=976,room_chunks=61,room_padding_bytes=1,peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),emulator=old['emulator'],baseline153_archive_verified=True,source_provenance_verified=True,changed_production_inputs=changed,private_kernel_changed_files=[],shared_alignment_mask_table_bytes=16,partition_mask_changed=True,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,beginner_egg_behavior_unchanged=True,gameplay_unchanged=True,admission_comparison=comparison,composition_comparison=composition_comparison,preparation_comparison=preparation_comparison,uniform_tint_work=12,underlay_work=20,shared_constant_time_masks=True,flash_saved=10,coverage_call_cycles_saved=8,coverage_stack_bytes_saved=1,full_x_preserved_in_r22=True,tint_implementation_unchanged=True,append_fixture_rerun=True,spawn_feet_visible_pixels=6,spawn_feet_covered_pixels=32,spawn_feet_scenery_priority=True,spawn_tints_preserved=True,units=units,paired=paired,native_parity=parity,attract=attract,audio=audio,no_spi_audio=no_spi,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,packrom_dependency=True,single_uze=True,offline_build_passed=True,score_service_limitation=limit,hardware_tested=False,live_tls_current_build_not_retested=True)
assert report['peak_stack']==145 and report['minimum_untouched_stack']==32
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration284-verification.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ('rom_sha256','program_bytes','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
