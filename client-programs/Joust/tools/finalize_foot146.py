"""Verify and archive the packed footstep indices, preview loading and single-file packaging in build 146."""
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from pathlib import Path
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration275-build145';dest=n/'iteration276-build146'
read=lambda p:json.loads(p.read_text())
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
old=read(n/'iteration275-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
for rel in ('kernel/uzeboxCore.c','kernel/uzeboxVideoEngine.c','kernel/videoMode13/videoMode13.c','joust_net.c','src/ram.c','src/platform_stub.c','joust_prediction.c'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
assert sha(ROOT/'include/joust7800_native145_ram_layout.h')==sha(base/'source/include/joust7800_native_ram_layout.h')
assert (ROOT/'src/view_tilesprites.c').read_text().replace('R8Array(GameObjectFootstepAnimIndex,obj)','RP(GameObjectFootstepAnimIndex)[obj]')==(base/'source/src/view_tilesprites.c').read_text()
packed=(ROOT/'include/joust7800_packed_flags.h').read_text()
normalized,count=re.subn(r'#ifdef JOUST_NATIVE_COMPACT_FOOT_INDEX\n.*?\n#endif\n','',packed,flags=re.S)
assert count==3 and normalized==(base/'source/include/joust7800_packed_flags.h').read_text()
# The unit runner's critical path is unchanged; stress helpers gain explicit fields.
old_runner=(base/'source/tests/native_video_headless.c').read_text();runner=(ROOT/'tests/native_video_headless.c').read_text()
start=runner.index('  if(argc>3 && (!strcmp(argv[3],"span")');end=runner.index('  unsigned stress=',start)
assert runner[start:end]==old_runner[old_runner.index('  if(argc>3 && (!strcmp(argv[3],"span")'):old_runner.index('  unsigned stress=')]
normalized,count=re.subn(r'#ifdef JOUST_NATIVE_COMPACT_(?:WAVE_FLAGS|FOOT_INDEX)\n.*?\n#endif\n','',runner,flags=re.S)
assert count==4 and normalized==old_runner
original=(base/'source/joust_prediction.c').read_text();at=original.index('void JoustPreview_Load(');end=original.index('\n#endif',at)
assert (ROOT/'docs/reference/prediction_load.c.txt').read_text().split('*/\n',1)[1]==original[at:end]+'\n'
from joust_ram_layout import RamLayout
previous_layout=RamLayout(True,revision=145);layout=RamLayout(True)
assert previous_layout.size==998 and layout.size==988 and layout.flags_offset==956 and layout.wave_offset==987
before_addresses={b+i for b,count,_ in previous_layout.regions for i in range(count)}
after_addresses={b+i for b,count,_ in layout.regions for i in range(count)}
assert before_addresses-after_addresses==set(range(0x1ff2,0x1ffc)) and not after_addresses-before_addresses
for slot in range(10):assert layout.field(0x1ff2+slot)==(956+15+slot,5,7)
# Existing live flag fields leave bits 5..7 unused in slots 15..24.
for slot in range(15,25):
 used=0
 for count,shift,mask in [(10,0,1),(25,1,1),(10,2,1),(25,3,3),(10,5,3)]:
  if slot<count:used|=mask<<shift
 assert not used&224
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
assert set(changed)==set('include/joust7800_native145_ram_layout.h include/joust7800_native_ram_layout.h include/joust7800_packed_flags.h src/view_tilesprites.c tools/build_native.py tools/native_egg_avr.S tools/native_packed_code_avr.S tools/native_packed_flags_avr.inc tools/native_packed_ram_writer_avr.S tools/native_prediction_avr.S tools/prepare_dependency.py'.split()),changed
compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0];assert '7.3.0' in compiler
rom=ROOT/'default/JOUST78.UZE';digest=sha(rom);image=rom.read_bytes()
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:]
program=0;offset=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 row=bytes.fromhex(line[1:]);length=row[0];address=int.from_bytes(row[1:3],'big')
 if row[3]==4:offset=int.from_bytes(row[4:6],'big')<<16
 if row[3]==0:
  assert image[512+offset+address:512+offset+address+length]==row[4:4+length];program+=length
assert program==61294
assert all(x in (n/'sram_budget.txt').read_text() for x in ('Fixed SRAM: 1951','RAM tiles: 61','Stack space: 193','Required stack reserve: 176'))
assert '146' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path,sizes=False):
 return {v[-1]:int(v[1 if sizes else 0],16) for l in subprocess.check_output(['avr-nm',*(['-S'] if sizes else ['-n']),str(path)],text=True).splitlines() if len(v:=l.split())==(4 if sizes else 3)}
elf=n/'JOUST78.elf';symbols=nm(elf);sizes=nm(elf,True);previous_sizes=nm(base/'JOUST78.elf',True)
symbol_changes={k:(previous_sizes[k],sizes[k]) for k in sizes.keys()&previous_sizes.keys() if previous_sizes[k]!=sizes[k]}
assert symbol_changes=={'JoustPackedReadCode':(84,100),'SpawnNewBird':(426,440),'RunAllBirdsProcessing':(296,310),'ProcessFootstepAnimation':(134,168),'ram':(998,988),'JoustView_BirdRange':(796,802),'JoustWritePackedRam':(110,122),'ClearSkidStateAndSound':(80,94),'JoustPackedWriteCode':(108,130),'JoustPreview_Load':(164,208),'ProcessPlayerInput':(584,598)},symbol_changes
assert sizes['ram']==988 and sizes['WaitVsync']==30 and sizes['UartReadChar']==38
assert not any(k.startswith(('Ref','foot_result','load_result')) for k in symbols)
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
foot=read(n/'foot146-final2-unit/result.json');ground=read(n/'ground146-final2-unit/result.json');preview=read(n/'preview146-final2-unit/result.json');counterexample=read(n/'preview145-counterexample/result.json');unit=read(n/'flags146-unit/result.json');writer=read(n/'writer146-unit/writer146-verification.json');egg=read(n/'egg146-unit/egg-assembly-verification.json');map_unit=read(n/'map146-unit/result.json')
request=read(n/'join_request146-assembly.json');reply=read(n/'join_reply146-assembly.json');packaging=read(n/'packaging146-result.json')
assert foot['cases']==104960 and ground['cases']==59392 and preview['cases']==10240 and preview['result']==165
assert counterexample['result']==90 and counterexample['error']==1 and counterexample['difference']==7 and counterexample['cases']==10
assert unit['cases']==22784 and writer['cases']==65536 and egg['cases']==8192 and request['cases']==16128 and reply['cases']==10976
assert packaging['rom_sha256']==digest and packaging['packrom_dependency'] and packaging['byte_identical_to_legacy_packaging'] and not packaging['separate_runtime_data_required']
assert (n/'JOUST-DATA.bin').read_bytes()==image[61952:]
assert all(value==255 for value in image[512+program:61952])
assert 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text()
assert 'Dependency file: native/JOUST-DATA.bin' in (n/'packrom.log').read_text()
def get(memory,us,name,length):return bytes(memory[((us[name]&4095)+i)&4095] for i in range(length))
def result(fixture,prefix,count_name,count,width=2,want=165):
 us=nm(fixture);memory=fixture.with_suffix('.sram').read_bytes();assert len(memory)==4096
 assert get(memory,us,prefix+'_result',1)==bytes([want])
 assert int.from_bytes(get(memory,us,count_name,width),'little')==count
 return us,memory
for row in foot['batches']:
 fixture=n/'foot146-final2-unit'/f"foot{row['mode']}_{row['first']}.elf";us,memory=result(fixture,'foot','foot_cases',row['cases'],4)
 assert get(memory,us,'foot_error',1)==b'\0'
 pattern=90 if row['mode']==0 and row['first']==0 else row['first']+63;value=255 if row['mode']==0 and row['first']==0 else 7
 expected=bytearray((i*37+pattern)&255 for i in range(988));expected[956+24]=(pattern&31)|((value&7)<<5);expected[956+24]|=26
 for slot in range(10,15):expected[956+slot]&=~96
 expected[layout.offset(0x1ffc)]=value
 assert get(memory,us,'storage',990)==b'\0'+expected+b'\0'
for row in ground['batches']:
 fixture=n/'ground146-final2-unit'/f"ground{row['first']}.elf";us,memory=result(fixture,'ground','ground_case',row['cases'])
 assert get(memory,us,'ram',988)==get(memory,us,'expected',988)
for folder,want,count in [('preview146-final2-unit',165,10240),('preview145-counterexample',90,10)]:
 us,memory=result(n/folder/'load.elf','load','load_cases',count,want=want)
 assert get(memory,us,'load_error',1)==bytes([0 if want==165 else 1])
 if want==165:
  assert get(memory,us,'ram',988)==get(memory,us,'expected_ram',988)
  assert get(memory,us,'actual',1)==b'\x69' and get(memory,us,'actual',21)[-1]==150
us,memory=result(n/'flags146-unit/flags.elf','flag','flag_cases',22784,4)
expected=bytearray((i*37+90)&255 for i in range(988));expected[987]=16
assert get(memory,us,'flag_error',1)==b'\0' and get(memory,us,'storage',990)==b'\0'+expected+b'\0'
for row in writer['batches']:
 fixture=n/'writer146-unit'/f"writer0_{row['part']}.elf";count=(row['part']+1)*8192;us,memory=result(fixture,'writer','writer_case',count,4)
 assert get(memory,us,'writer_error',1)==get(memory,us,'writer_zero',1)==b'\0'
 last=count-1;expected=bytearray([105])*990;expected[1+last%988]=(last*137+(last>>8))&255
 assert get(memory,us,'storage',990)==expected and int.from_bytes(get(memory,us,'translated',2),'little')==last
us,memory=result(n/'egg146-unit/egg_check.elf','egg_asm','egg_case',8192)
assert get(memory,us,'ram',988)==get(memory,us,'expected',988)
assert map_unit['live_addresses']==988 and map_unit['removed_addresses']==50
fixtures=list((n/'map146-unit').glob('*.elf'));assert len(fixtures)==51
for fixture in fixtures:
 us,memory=result(fixture,'map','map_cases',988 if fixture.stem=='live' else 0)
 assert get(memory,us,'map_error',1)==b'\0' and get(memory,us,'storage',990)==bytes([105])*990
for kind,count in [('request',16128),('reply',10976)]:
 us,memory=result(n/('join_'+kind+'_check.elf'),'join_'+kind,'join_'+kind+'_case',count)
 assert get(memory,us,'join_'+kind+'_error',1)==b'\0' and get(memory,us,'game',996)==get(memory,us,'expected_game',996)
paired=read(n/'room146-final2/result.json');attract=read(n/'attract146-final/result.json');audio=read(n/'audio146-final/result.json');no_spi=read(n/'audio146-final-no-spi/result.json');parity=read(n/'foot146-parity-final2/result.json')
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
assert parity['current_ram_bytes']==988 and parity['baseline_ram_bytes']==998
probes=[attract,*paired['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False'],parity['stack_probes'][-1]]
for q in [*probes,parity['stack_probes'][0]]:assert q['stack_guard']==16 and q['stack_available']==(183 if q is parity['stack_probes'][0] else 193) and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==q['stack_available']
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'spi',cases),(Path('/tmp/joust146-final-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust146-'+('video' if backend=='spi' else 'synth')+'-final.log').read_text()
 for name in names:
  s=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in s and 'pace_misses=0' in s and 'logic-field image-hold failures=0' in s
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',s)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',s)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',s)[1]),stack=int(re.search(r'stack high-water=(\d+)',s)[1]),guard=int(re.search(r'untouched_guard=(\d+)',s)[1])))
 assert '61 additional sprite cells; all slots 0..60 referenced' in log
assert sum(m['fields'] for m in metrics)==9220 and min(m['guard'] for m in metrics)>=16
assert Path('/tmp/joust146-final-offline/JOUST78.elf').exists()
assert 'Native build: /tmp/joust146-final-offline/JOUST78.hex' in Path('/tmp/joust146-offline-final.log').read_text()
peak=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]);untouched=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]);assert peak==145 and untouched==48
assert not dest.exists(),dest
dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,elf,n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):copy(path,path.name)
for name in ('build','video','attract','room','synth','audio','foot','ground','preview','preview-baseline','writer','egg','flags','join-request','join-reply','map','parity','no-spi','offline'):copy(Path('/tmp/joust146-'+name+('.log' if name=='preview-baseline' else '-final.log')),name+'.log')
(dest/'wait-vsync-disassembly.txt').write_text(wait_disassembly)
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration275-verification.json','baseline145-verification.json')
for folder in ('room146-final2','attract146-final','audio146-final','audio146-final-no-spi','foot146-parity-final2'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):
  assert len(read(scopes))==19;copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'foot146-parity-final2/states.bin','parity-input-states.bin')
for folder in ('foot146-final2-unit','ground146-final2-unit','preview146-final2-unit','preview145-counterexample','flags146-unit','writer146-unit','egg146-unit','map146-unit'):
 for path in sorted((n/folder).iterdir()):
  if path.is_file() and path.suffix in ('.elf','.hex','.sram','.json','.S','.c','.h'):copy(path,Path(folder)/path.name)
for kind in ('request','reply'):
 for suffix in ('.elf','.hex','.sram'):
  path=n/('join_'+kind+'_check'+suffix);copy(path,path.name)
 for name in ('join_'+kind+'146-assembly.json','join_'+kind+'_reference.c'):copy(n/name,name)
for name in ('JOUST-DATA.bin','gameinfo.properties','packrom.log','packaging146-result.json'):copy(n/name,name)
copy(Path('/tmp/joust146-packaging-final.log'),'packaging.log')
copy(n/'kernel/joust_ram_translate.S','active-ram-translator.S');copy(n/'kernel/joust_asm_offsets.h','active-asm-offsets.h')
sources=[str(path.relative_to(base/'source')) for path in (base/'source').rglob('*') if path.is_file()]
sources += [str(path.relative_to(ROOT)) for path in inputs]
sources += 'tools/finalize_foot146.py tools/check_foot146_rom_parity.py tools/check_foot_index146.py tests/native_foot_index146_avr.c tools/check_preview_load146.py tests/native_preview_load146_avr.c docs/reference/prediction_load.c.txt tools/check_ground146.py tests/native_ground146_avr.c tools/check_foot_map146.py tests/native_foot_map146_avr.c tools/check_wave_flags146.py tests/native_wave_flags146_avr.c tools/check_writer146.py tests/native_writer146_avr.c tools/check_egg146.py tests/native_egg146_avr.c tools/check_net_join_request146.py tools/check_net_join_reply146.py docs/iteration_276_packed_footstep_indices.md tools/joust_ram_layout.py'.split()
for rel in sorted(set(sources)):copy(ROOT/rel,Path('source')/rel)
copy(ROOT/'default/audio-complete/JOUST.SFX','JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');assert not limit['authenticated_scores_verified'] and limit['weak_hook_returns_zero'] and limit['adapter_has_no_score_override']
assert sha(emulator/'third_party/uzenet/src/un_endpoint.c')==limit['endpoint_sha256']
copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=146,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,flash_cost_this_build=program-old['program_bytes'],compiler=compiler,ram_tiles=61,fixed_sram=1951,stack_available=193,required_stack_reserve=176,required_test_guard=16,game_state_bytes=988,room_payload_bytes=991,room_wire_bytes=992,room_padding_bytes=1,room_chunks=62,ram_saved_this_build=10,foot_index_slots=10,foot_index_bits=3,shared_flag_slots=[15,24],all_timer_widths_unchanged=True,packed_preview_loader_corrected=True,peak_stack=peak,minimum_untouched_stack=untouched,emulator=old['emulator'],baseline145_archive_verified=True,baseline145_sha256=old['rom_sha256'],baseline145_manifest_sha256=sha(n/'iteration275-verification.json'),source_provenance_verified=True,changed_production_inputs=changed,symbol_changes=symbol_changes,foot_unit=foot,ground_unit=ground,preview_unit=preview,prior_loader_counterexample=counterexample,writer_unit=writer,egg_unit=egg,flag_unit=unit,map_unit=map_unit,join_request_unit=request,join_reply_unit=reply,packaging=packaging,private_kernel_unchanged=True,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,paired=paired,attract=attract,audio=audio,no_spi_audio=no_spi,native_parity=parity,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,offline_build_passed=True,score_service_limitation=limit,live_tls_current_build_not_retested=True,online_leaderboard_ui_enabled=False,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration276-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
