"""Verify and archive the compact rollback-stack change in local build 144."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration273-build143';dest=n/'iteration274-build144'
read=lambda p:json.loads(p.read_text())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration273-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
for rel in ('kernel/uzeboxCore.c','kernel/uzeboxVideoEngine.c','kernel/videoMode13/videoMode13.c','joust_net.c','src/ram.c','src/platform_stub.c','include/joust7800_native_ram_layout.h','tests/native_video_headless.c'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
assert (ROOT/'docs/reference/object_plan_build143.h.txt').read_bytes()==(base/'source/tools/native_object_plan.h').read_bytes()
# Verify both old and final build-time provenance, including all linked sources.
def provenance(source,baseline):
 block=source[source.index('        inputs=[ROOT/'):source.index('        for source in inputs:')]
 ctx=dict(ROOT=ROOT,args=SimpleNamespace(kernel=ROOT/'kernel',uzenet_firmware=ROOT/'firmware-client'));exec(textwrap.dedent(block),ctx)
 inputs=ctx['inputs'];h=hashlib.sha256(b'Joust v1 development source provenance\0')
 for path in inputs:
  chosen=base/'source'/path.relative_to(ROOT) if baseline else path
  assert chosen.exists(),chosen
  h.update(chosen.read_bytes().replace(b'\r\n',b'\n'))
 h.update((ROOT/'default/audio-complete/JOUST.SFX').read_bytes());h.update(str((184,38)).encode())
 return h.hexdigest(),inputs
previous_digest,_=provenance((base/'source/tools/build_native.py').read_text(),True)
current_digest,inputs=provenance((ROOT/'tools/build_native.py').read_text(),False)
assert previous_digest==(base/'network-source-sha256.txt').read_text().strip()
assert current_digest==(n/'network-source-sha256.txt').read_text().strip()
changed=[]
for path in inputs:
 previous=base/'source'/path.relative_to(ROOT)
 assert previous.exists(),previous
 if path.read_bytes()!=previous.read_bytes():changed.append(str(path.relative_to(ROOT)))
assert set(changed)=={'tools/build_native.py','tools/native_object_plan.h','tools/native_mark_cells_avr.S','tools/native_plan_sprite_avr.S'},changed
assert (ROOT/'tools/build_native.py').read_text().replace("default=144,help='UzeNet","default=143,help='UzeNet")== (base/'source/tools/build_native.py').read_text()
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 144','NETWORK_BUILD ?= 143')==(base/'source/default/Makefile').read_text()
compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0];assert '7.3.0' in compiler
rom=ROOT/'default/JOUST78.UZE';digest=sha(rom);image=rom.read_bytes()
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:]
program=0;offset=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 row=bytes.fromhex(line[1:]);length=row[0];address=int.from_bytes(row[1:3],'big')
 if row[3]==4:offset=int.from_bytes(row[4:6],'big')<<16
 if row[3]==0:
  assert image[512+offset+address:512+offset+address+length]==row[4:4+length];program+=length
assert program==60784
assert all(x in (n/'sram_budget.txt').read_text() for x in ('Fixed SRAM: 1968','RAM tiles: 61','Stack space: 176','Required stack reserve: 176'))
assert '144' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path,sizes=False):
 return {v[-1]:int(v[1 if sizes else 0],16) for l in subprocess.check_output(['avr-nm',*(['-S'] if sizes else ['-n']),str(path)],text=True).splitlines() if len(v:=l.split())==(4 if sizes else 3)}
elf=n/'JOUST78.elf';symbols=nm(elf);sizes=nm(elf,True);previous_sizes=nm(base/'JOUST78.elf',True)
assert {k:(previous_sizes[k],sizes[k]) for k in sizes.keys()&previous_sizes.keys() if previous_sizes[k]!=sizes[k]}=={'JoustMarkCells':(208,220),'JoustPlanSprite':(372,382)}
assert sizes['ram']==1005 and sizes['WaitVsync']==30 and sizes['UartReadChar']==38
assert not any(k.startswith(('Ref','delta_result','plan_result')) for k in symbols)
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('remote','get-url','origin')=='https://github.com/weber21w/cuzebox-ex.git'
assert git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
unit=read(n/'plan144-unit/object-plan81-transactions.json');delta=read(n/'delta144-unit/result.json')
assert unit['cases']==32768 and unit['transactions']==65536 and unit['geometry']['max_cells']==11
assert delta['cases']==5520 and delta['cells']==460 and delta['slots']==12
baseline_unit=Path('/tmp/joust144-baseline-plan')
for name in ('native_object_plan.h','native_mark_cells_avr.S','native_plan_sprite_avr.S'):
 assert sha(baseline_unit/name)==sha(base/'source/tools'/name),name
previous_timing=json.loads(re.search(r'AVR critical cycles (\{.*\})',Path('/tmp/joust144-unit-baseline.log').read_text())[1])
assert previous_timing['cases']==32768 and previous_timing['asm_max']==3393 and unit['timing']['asm_max']==3531
# Independently decode final machine results rather than trusting JSON summaries.
for folder,stem,marker,count_name,count in [('plan144-unit','object_plan_check','plan','plan_case',32768),('delta144-unit','delta_check','delta','delta_cases',5520)]:
 fixture=n/folder/(stem+'.elf');us=nm(fixture);memory=fixture.with_suffix('.sram').read_bytes();at=lambda name:us[name]&4095
 assert len(memory)==4096 and memory[at(marker+'_result')]==165 and memory[at(marker+'_error')]==0
 width=4 if count_name=='plan_case' else 2
 assert int.from_bytes(memory[at(count_name):at(count_name)+width],'little')==count
paired=read(n/'room144-final/result.json');attract=read(n/'attract144-final/result.json');audio=read(n/'audio144-final/result.json');no_spi=read(n/'audio144-final-no-spi/result.json');parity=read(n/'stack144-parity/result.json')
assert paired['rom_sha256']==attract['rom_sha256']==parity['rom_sha256']==digest
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(all(row) for row in paired['both_seat_reentry']) and all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps']) and paired['uart_errors']==0
assert attract['two_ai_players'] and attract['wave']==20 and attract['peak_birds']>=8
assert all(attract[k] for k in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert no_spi['True']['status']==3 and no_spi['False']['status']==1
assert all(no_spi[k]['audio_enabled'] and no_spi[k]['fallback_game_started'] for k in ('True','False'))
assert parity['updates']==384 and parity['fixtures']==96 and parity['mismatches']==0 and parity['full_surviving_physical_game_ram_compared']
assert parity['current_ram_bytes']==parity['baseline_ram_bytes']==1005
probes=[attract,*paired['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False'],parity['stack_probes'][-1]]
for q in [*probes,parity['stack_probes'][0]]:assert q['stack_guard']==16 and q['stack_available']==176 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==176
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'spi',cases),(Path('/tmp/joust144-final-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust144-'+('video' if backend=='spi' else 'synth')+'-final.log').read_text()
 for name in names:
  s=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in s and 'pace_misses=0' in s and 'logic-field image-hold failures=0' in s
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',s)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',s)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',s)[1]),stack=int(re.search(r'stack high-water=(\d+)',s)[1]),guard=int(re.search(r'untouched_guard=(\d+)',s)[1])))
 assert '61 additional sprite cells; all slots 0..60 referenced' in log
assert sum(m['fields'] for m in metrics)==9220 and min(m['guard'] for m in metrics)>=16
assert Path('/tmp/joust144-final-offline/JOUST78.elf').exists()
assert 'Native build: /tmp/joust144-final-offline/JOUST78.hex' in Path('/tmp/joust144-offline-final.log').read_text()
peak=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]);untouched=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]);assert peak==145 and untouched==31
profile=read(n/'stack144-path/result.json');assert profile['rom_sha256']==digest and profile['depth']==145 and profile['hit']['slot']==2
assert profile['hit']['pc']*2==symbols['no_render']+84
assert profile['registers']['pc']*2==symbols['ReadControllers'] and profile['registers']['sp']==0x1100-145-1
interrupt_disassembly=subprocess.check_output(['avr-objdump','-d',f"--start-address={profile['hit']['pc']*2-4}",f"--stop-address={profile['hit']['pc']*2+8}",str(elf)],text=True)
assert 'ReadControllers' in interrupt_disassembly
assert not dest.exists(),dest
dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,elf,n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):copy(path,path.name)
for name in ('build','video','attract','room','synth','audio','unit','unit-baseline','delta','parity','no-spi','offline','profile'):copy(Path('/tmp/joust144-'+name+'-final.log') if name!='unit-baseline' else Path('/tmp/joust144-unit-baseline.log'),name+'.log')
(dest/'stack-interrupt-disassembly.txt').write_text(interrupt_disassembly)
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration273-verification.json','baseline143-verification.json')
for folder in ('room144-final','attract144-final','audio144-final','audio144-final-no-spi','stack144-parity'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):
  assert len(read(scopes))==19;copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'stack144-parity/states.bin','parity-input-states.bin')
for folder in ('plan144-unit','delta144-unit'):
 for path in sorted((n/folder).iterdir()):
  if path.is_file():copy(path,Path(folder)/path.name)
for path in Path('/tmp/joust144-baseline-plan').iterdir():
 if path.is_file():copy(path,Path('baseline-plan')/path.name)
for folder in (n/'stack144-path',Path('/tmp/joust144-stack-profile')):
 for name in ('result.json','config.cfg'):
  if (folder/name).exists():copy(folder/name,Path(folder.name)/name)
copy(n/'kernel/joust_ram_translate.S','active-ram-translator.S');copy(n/'kernel/joust_asm_offsets.h','active-asm-offsets.h')
sources=[str(path.relative_to(base/'source')) for path in (base/'source').rglob('*') if path.is_file()]
sources += [str(path.relative_to(ROOT)) for path in inputs]
sources += 'tools/finalize_stack144.py tools/check_stack144_rom_parity.py tools/check_compact_delta144.py tools/profile_stack_path.py tests/native_compact_delta_avr.c tools/check_object_plan.py tests/native_object_plan_avr.c docs/reference/object_plan_build143.h.txt docs/iteration_274_compact_rollback_stack.md'.split()
for rel in sorted(set(sources)):copy(ROOT/rel,Path('source')/rel)
copy(ROOT/'default/audio-complete/JOUST.SFX','JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');assert not limit['authenticated_scores_verified'] and limit['weak_hook_returns_zero'] and limit['adapter_has_no_score_override']
assert sha(emulator/'third_party/uzenet/src/un_endpoint.c')==limit['endpoint_sha256']
copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=144,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,flash_cost_this_build=program-old['program_bytes'],compiler=compiler,ram_tiles=61,fixed_sram=1968,stack_available=176,required_stack_reserve=176,required_test_guard=16,game_state_bytes=1005,room_payload_bytes=1008,room_chunks=63,rollback_local_bytes_before=25,rollback_local_bytes=15,visitor_register_saves_delayed=2,previous_peak_stack=old['peak_stack'],peak_stack=peak,minimum_untouched_stack=untouched,stack_reserve_lowered=False,emulator=old['emulator'],baseline143_archive_verified=True,baseline143_sha256=old['rom_sha256'],baseline143_manifest_sha256=sha(n/'iteration273-verification.json'),source_provenance_verified=True,changed_production_inputs=changed,planner_unit=unit,previous_planner_timing=previous_timing,delta_unit=delta,private_kernel_unchanged=True,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,paired=paired,attract=attract,audio=audio,no_spi_audio=no_spi,native_parity=parity,stack_path=profile,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,offline_build_passed=True,score_service_limitation=limit,live_tls_current_build_not_retested=True,online_leaderboard_ui_enabled=False,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration274-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
