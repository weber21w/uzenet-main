"""Verify and archive the packed wave flags and padded Room transfer in local build 145."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration274-build144';dest=n/'iteration275-build145'
read=lambda p:json.loads(p.read_text())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration274-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
for rel in ('kernel/uzeboxCore.c','kernel/uzeboxVideoEngine.c','kernel/videoMode13/videoMode13.c','src/ram.c','src/platform_stub.c','tests/native_video_headless.c','tools/native_plan_sprite_avr.S','tools/native_mark_cells_avr.S'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
assert sha(ROOT/'include/joust7800_native144_ram_layout.h')==sha(base/'source/include/joust7800_native_ram_layout.h')
# The seven assembly consumers change only wave accesses and grouped resets.
flag_names=['LevelWasSurvived','PlayersWereATeam','PlayerWasGladiator','PterryWave','IsEggWave','SurvivalWaveFlag','TeamWaveFlag','GladiatorWaveFlag']
for name in ('native_game_init_avr.S','native_joust_avr.S','native_wave_transition_avr.S','native_wave_setup_avr.S','native_es_actions_avr.S','native_score_avr.S','native_autopilot_avr.S'):
 source=(base/'source/tools'/name).read_text();pattern='|'.join(flag_names)
 source=re.sub(r'lds (r\d+),ram\+JO_('+pattern+r')\b',r'JW_LOAD \1,JO_\2',source)
 source=re.sub(r'sts ram\+JO_('+pattern+r'),(r\d+)',r'JW_STORE \2,JO_\1',source)
 if name=='native_game_init_avr.S':source=source.replace('GZSET JO_IsEggWave,r18,JO_BridgeBurningWidth','JW_STORE r18,JO_IsEggWave')
 source=source.replace('#include "joust_asm_offsets.h"','#include "joust_asm_offsets.h"\n#include "native_wave_flags_avr.inc"',1)
 block=''.join('    JW_STORE r1,JO_'+field+'\n' for field in ['LevelWasSurvived','PlayersWereATeam','PlayerWasGladiator','SurvivalWaveFlag','TeamWaveFlag','GladiatorWaveFlag','PterryWave'])
 if name in ('native_wave_setup_avr.S','native_autopilot_avr.S'):source=source.replace(block,'    JW_RESET r18\n')
 assert source==(ROOT/'tools'/name).read_text(),name
packed=(ROOT/'include/joust7800_packed_flags.h').read_text()
normalized,count=re.subn(r'#ifdef JOUST_NATIVE_COMPACT_WAVE_FLAGS\n.*?\n#endif\n','',packed,flags=re.S)
assert count==3 and normalized==(base/'source/include/joust7800_packed_flags.h').read_text()
assert (ROOT/'joust_net.c').read_text().replace('typedef char join_state_must_fill_chunks[(JOUST_ROOM_STATE_BYTES>=JOUST7800_RAM_SIZE+3u && JOUST_ROOM_STATE_BYTES%16u==0)?1:-1];','typedef char join_state_must_fill_chunks[((JOUST7800_RAM_SIZE+3u)%16u)==0?1:-1];')==(base/'source/joust_net.c').read_text()
from joust_ram_layout import RamLayout
previous_layout=RamLayout(True,revision=144);layout=RamLayout(True)
assert previous_layout.size==1005 and layout.size==998 and layout.wave_offset==997
before_addresses={b+i for b,count,_ in previous_layout.regions for i in range(count)}
after_addresses={b+i for b,count,_ in layout.regions for i in range(count)}
assert before_addresses-after_addresses==set(range(0x98,0x9d))|set(range(0x26c1,0x26c4))
assert after_addresses-before_addresses=={0x27f6}
# Verify both old and final build-time provenance, including all linked sources.
def provenance(source,baseline):
 block=source[source.index('        inputs=[ROOT/'):source.index('        for source in inputs:')]
 ctx=dict(ROOT=ROOT,args=SimpleNamespace(kernel=ROOT/'kernel',uzenet_firmware=ROOT/'firmware-client'));exec(textwrap.dedent(block),ctx)
 inputs=ctx['inputs']
 if baseline:inputs=[path for path in inputs if (base/'source'/path.relative_to(ROOT)).exists()]
 h=hashlib.sha256(b'Joust v1 development source provenance\0')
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
 if not previous.exists() or path.read_bytes()!=previous.read_bytes():changed.append(str(path.relative_to(ROOT)))
assert set(changed)==set('include/joust7800_native144_ram_layout.h include/joust7800_native_ram_layout.h include/joust7800_packed_flags.h include/joust7800_ram.h joust_net.c tools/build_native.py tools/native_autopilot_avr.S tools/native_es_actions_avr.S tools/native_game_init_avr.S tools/native_joust_avr.S tools/native_net_join_reply_avr.S tools/native_net_join_request_avr.S tools/native_packed_code_avr.S tools/native_packed_ram_writer_avr.S tools/native_score_avr.S tools/native_wave_flags_avr.inc tools/native_wave_setup_avr.S tools/native_wave_transition_avr.S'.split()),changed
assert (ROOT/'default/Makefile').read_text().replace('NETWORK_BUILD ?= 145','NETWORK_BUILD ?= 144')==(base/'source/default/Makefile').read_text()
compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0];assert '7.3.0' in compiler
rom=ROOT/'default/JOUST78.UZE';digest=sha(rom);image=rom.read_bytes()
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:]
program=0;offset=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 row=bytes.fromhex(line[1:]);length=row[0];address=int.from_bytes(row[1:3],'big')
 if row[3]==4:offset=int.from_bytes(row[4:6],'big')<<16
 if row[3]==0:
  assert image[512+offset+address:512+offset+address+length]==row[4:4+length];program+=length
assert program==61074
assert all(x in (n/'sram_budget.txt').read_text() for x in ('Fixed SRAM: 1961','RAM tiles: 61','Stack space: 183','Required stack reserve: 176'))
assert '145' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path,sizes=False):
 return {v[-1]:int(v[1 if sizes else 0],16) for l in subprocess.check_output(['avr-nm',*(['-S'] if sizes else ['-n']),str(path)],text=True).splitlines() if len(v:=l.split())==(4 if sizes else 3)}
elf=n/'JOUST78.elf';symbols=nm(elf);sizes=nm(elf,True);previous_sizes=nm(base/'JOUST78.elf',True)
symbol_changes={k:(previous_sizes[k],sizes[k]) for k in sizes.keys()&previous_sizes.keys() if previous_sizes[k]!=sizes[k]}
assert symbol_changes=={'AwardEndOfWaveBonuses':(144,208),'StartPlayerDeath':(330,338),'JoustPackedReadCode':(60,84),'JoustWritePackedRam':(86,110),'DeadPlayerChecks':(80,88),'InitializeNewGame':(182,192),'RunActiveESRoutine':(1096,1102),'ram':(1005,998),'InitializeWave':(148,160),'HandlePlayerAndBirdCollision':(278,306),'JoustPackedWriteCode':(70,108),'JoustNet_JoinRequest':(222,234),'JoustNet_JoinReply':(206,214),'SetupWaveForCurrentLevel':(346,406),'UpdateAIParametersForLevel':(132,114)},symbol_changes
assert sizes['ram']==998 and sizes['WaitVsync']==30 and sizes['UartReadChar']==38
assert not any(k.startswith(('Ref','flag_result','enemy_result')) for k in symbols)
wait_disassembly=subprocess.check_output(['avr-objdump','-d',f"--start-address={symbols['WaitVsync']}",f"--stop-address={symbols['WaitVsync']+30}",str(elf)],text=True)
assert len(re.findall('rcall',wait_disassembly))==2
for name in ('JoustNet_Pump','JoustNet_Stop'):
 if name not in symbols:continue
 dis=subprocess.check_output(['avr-objdump','-d',f"--start-address={symbols[name]}",f"--stop-address={symbols[name]+sizes[name]}",str(elf)],text=True)
 assert re.search(r'rcall.*<UartReadChar>',dis)
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('remote','get-url','origin')=='https://github.com/weber21w/cuzebox-ex.git'
assert git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
unit=read(n/'flags145-unit/result.json');setup=read(n/'waves145-unit/wave145-setup-verification.json');bonuses=read(n/'bonuses145-unit/wave145-transition-verification.json')
request=read(n/'join_request145-assembly.json');reply=read(n/'join_reply145-assembly.json')
assert unit['cases']==22784 and setup['cases']==16384 and bonuses['cases']==8192 and request['cases']==16384 and reply['cases']==11120
fixture=n/'flags145-unit/flags.elf';us=nm(fixture);memory=fixture.with_suffix('.sram').read_bytes();at=lambda name:us[name]&4095
assert memory[at('flag_result')]==165 and memory[at('flag_error')]==0 and int.from_bytes(memory[at('flag_cases'):at('flag_cases')+4],'little')==22784
expected=bytearray((i*37+90)&255 for i in range(998));expected[997]=16
assert bytes(memory[(at('storage')+i)&4095] for i in range(1000))==b'\0'+expected+b'\0'
for folder in ('waves145-unit','bonuses145-unit'):
 fixtures=list((n/folder).glob('*_check.elf'));assert len(fixtures)==(4 if folder=='waves145-unit' else 2)
 for fixture in fixtures:
  us=nm(fixture);memory=fixture.with_suffix('.sram').read_bytes();at=lambda name:us[name]&4095
  assert memory[at('enemy_result')]==165 and int.from_bytes(memory[at('enemy_case'):at('enemy_case')+2],'little')==4096
  assert memory[at('ram'):at('ram')+998]==memory[at('expected'):at('expected')+998]
for kind,count in [('request',16384),('reply',11120)]:
 fixture=n/('join_'+kind+'_check.elf');us=nm(fixture);memory=fixture.with_suffix('.sram').read_bytes();at=lambda name:us[name]&4095
 assert memory[at('join_'+kind+'_result')]==165 and memory[at('join_'+kind+'_error')]==0
 assert int.from_bytes(memory[at('join_'+kind+'_case'):at('join_'+kind+'_case')+2],'little')==count
map_unit=read(n/'map145-unit/result.json');assert map_unit['live_addresses']==998 and map_unit['removed_addresses']==40
fixtures=list((n/'map145-unit').glob('*.elf'));assert len(fixtures)==41
for fixture in fixtures:
 us=nm(fixture);memory=fixture.with_suffix('.sram').read_bytes();at=lambda name:us[name]&4095
 assert memory[at('map_result')]==165 and memory[at('map_error')]==0
 assert memory[at('storage'):at('storage')+1000]==bytes([105])*1000
 assert int.from_bytes(memory[at('map_cases'):at('map_cases')+2],'little')==(998 if fixture.stem=='live' else 0)
paired=read(n/'room145-final2/result.json');attract=read(n/'attract145-final2/result.json');audio=read(n/'audio145-final2/result.json');no_spi=read(n/'audio145-final2-no-spi/result.json');parity=read(n/'wave145-parity-final2/result.json')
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
assert parity['current_ram_bytes']==998 and parity['baseline_ram_bytes']==1005
probes=[attract,*paired['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False'],parity['stack_probes'][-1]]
for q in [*probes,parity['stack_probes'][0]]:assert q['stack_guard']==16 and q['stack_available']==(176 if q is parity['stack_probes'][0] else 183) and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==q['stack_available']
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'spi',cases),(Path('/tmp/joust145-final2-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust145-'+('video' if backend=='spi' else 'synth')+'-final.log').read_text()
 for name in names:
  s=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in s and 'pace_misses=0' in s and 'logic-field image-hold failures=0' in s
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',s)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',s)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',s)[1]),stack=int(re.search(r'stack high-water=(\d+)',s)[1]),guard=int(re.search(r'untouched_guard=(\d+)',s)[1])))
 assert '61 additional sprite cells; all slots 0..60 referenced' in log
assert sum(m['fields'] for m in metrics)==9220 and min(m['guard'] for m in metrics)>=16
assert Path('/tmp/joust145-final2-offline/JOUST78.elf').exists()
assert 'Native build: /tmp/joust145-final2-offline/JOUST78.hex' in Path('/tmp/joust145-offline-final.log').read_text()
peak=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]);untouched=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]);assert peak==145 and untouched==38
assert not dest.exists(),dest
dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,elf,n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):copy(path,path.name)
for name in ('build','video','attract','room','synth','audio','flags','setup','bonuses','join-request','join-reply','map','parity','no-spi','offline'):copy(Path('/tmp/joust145-'+name+'-final.log'),name+'.log')
(dest/'wait-vsync-disassembly.txt').write_text(wait_disassembly)
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration274-verification.json','baseline144-verification.json')
for folder in ('room145-final2','attract145-final2','audio145-final2','audio145-final2-no-spi','wave145-parity-final2'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):
  assert len(read(scopes))==19;copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'wave145-parity-final2/states.bin','parity-input-states.bin')
for folder in ('flags145-unit','waves145-unit','bonuses145-unit','map145-unit'):
 for path in sorted((n/folder).iterdir()):
  if path.is_file() and path.suffix in ('.elf','.hex','.sram','.json','.S','.c'):copy(path,Path(folder)/path.name)
for kind in ('request','reply'):
 for suffix in ('.elf','.hex','.sram'):
  path=n/('join_'+kind+'_check'+suffix);copy(path,path.name)
 for name in ('join_'+kind+'145-assembly.json','join_'+kind+'_reference.c'):copy(n/name,name)
copy(n/'kernel/joust_ram_translate.S','active-ram-translator.S');copy(n/'kernel/joust_asm_offsets.h','active-asm-offsets.h')
sources=[str(path.relative_to(base/'source')) for path in (base/'source').rglob('*') if path.is_file()]
sources += [str(path.relative_to(ROOT)) for path in inputs]
sources += 'tools/finalize_wave145.py tools/check_wave145_rom_parity.py tools/check_wave_flags145.py tests/native_wave_flags145_avr.c tools/check_wave_map145.py tests/native_wave_map145_avr.c tools/check_wave_setup145.py tools/check_wave_transition145.py tests/native_wave_setup_avr.c tests/native_wave_transition_avr.c tools/check_net_join_request145.py tools/check_net_join_reply145.py tests/native_net_join_request145_avr.c tests/native_net_join_reply145_avr.c docs/reference/network_join_request145.c.txt docs/reference/network_join_reply145.c.txt docs/iteration_275_packed_wave_flags.md tools/joust_ram_layout.py'.split()
for rel in sorted(set(sources)):copy(ROOT/rel,Path('source')/rel)
copy(ROOT/'default/audio-complete/JOUST.SFX','JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');assert not limit['authenticated_scores_verified'] and limit['weak_hook_returns_zero'] and limit['adapter_has_no_score_override']
assert sha(emulator/'third_party/uzenet/src/un_endpoint.c')==limit['endpoint_sha256']
copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=145,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,flash_cost_this_build=program-old['program_bytes'],compiler=compiler,ram_tiles=61,fixed_sram=1961,stack_available=183,required_stack_reserve=176,required_test_guard=16,game_state_bytes=998,room_payload_bytes=1001,room_wire_bytes=1008,room_padding_bytes=7,room_chunks=63,ram_saved_this_build=7,wave_flags_bytes=1,wave_flag_names=flag_names,all_timer_widths_unchanged=True,peak_stack=peak,minimum_untouched_stack=untouched,emulator=old['emulator'],baseline144_archive_verified=True,baseline144_sha256=old['rom_sha256'],baseline144_manifest_sha256=sha(n/'iteration274-verification.json'),source_provenance_verified=True,changed_production_inputs=changed,symbol_changes=symbol_changes,flag_unit=unit,map_unit=map_unit,wave_setup_unit=setup,bonus_unit=bonuses,join_request_unit=request,join_reply_unit=reply,private_kernel_unchanged=True,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,paired=paired,attract=attract,audio=audio,no_spi_audio=no_spi,native_parity=parity,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,offline_build_passed=True,score_service_limitation=limit,live_tls_current_build_not_retested=True,online_leaderboard_ui_enabled=False,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration275-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
