"""Audit build 143 and archive the final ROM, fixtures, logs and source snapshot."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,subprocess,textwrap
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration272-build142';dest=n/'iteration273-build143'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
old=read(n/'iteration272-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
assert sha(base/'JOUST78.UZE')==old['rom_sha256']
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
for rel in ('kernel/uzeboxCore.c','kernel/uzeboxVideoEngine.c','kernel/videoMode13/videoMode13.c','joust_net.c','src/ram.c'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
guard='#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || !JOUST_PACKED_BIRD_FLAGS\n'
platform=(ROOT/'src/platform_stub.c').read_text()
normalized,count=re.subn(re.escape(guard)+r'(.*?)\n#endif',r'\1',platform,flags=re.S)
assert count==5 and normalized==(base/'source/src/platform_stub.c').read_text()
assert (ROOT/'docs/reference/platform_stub_build142.c.txt').read_text()==normalized
assert sha(ROOT/'include/joust7800_native142_ram_layout.h')==sha(base/'source/include/joust7800_native_ram_layout.h')
metadata=read(ROOT/'docs/reference/native143_removed_ram.json')
removed={row['address']+i for row in metadata['ranges'] for i in range(row['length'])}
assert len(removed)==32
from joust_ram_layout import RamLayout
previous=RamLayout(True,revision=142);current=RamLayout(True)
assert previous.size==1037 and current.size==1005 and (current.size+3)%16==0
old_addresses={b+i for b,n,_ in previous.regions for i in range(n)}
new_addresses={b+i for b,n,_ in current.regions for i in range(n)}
assert old_addresses-new_addresses==removed and not new_addresses-old_addresses
assert current.flags_offset==974 and current.offset(0x2659)==909 and current.offset(0x27f0)==999
assert all(current.offset(0x52+i)==current.offset(0x52)+i for i in range(10))
for rel,start,end in [('tools/native_nmi_sfx_avr.S','    ldi r30,lo8(ram+JO_AUDV0)','    ret'),('tools/native_wave_transition_avr.S','    sts ram+JO_UnusedPlayerStateArray+\\n,r18','    sts ram+JO_TempSpawnUnsafeCounter')]:
 old_source=(base/'source'/rel).read_text();new_source=(ROOT/rel).read_text()
 at=old_source.index(start);stop=old_source.index(end,at)
 block=old_source[at:stop]
 assert new_source.replace('#if !JOUST_PACKED_BIRD_FLAGS\n'+block+'#endif\n',block)==old_source,rel
before=(base/'source/tools/native_background_init_avr.S').read_text()
after=(ROOT/'tools/native_background_init_avr.S').read_text()
assert after.replace('    /* Legacy RenderListCount has no native reader. */\n','    ldi r18,255\n    sts ram+JO_RenderListCount,r18\n')==before
def provenance(build_source,overrides,baseline=False):
 block=build_source[build_source.index('        inputs=[ROOT/'):build_source.index('        for source in inputs:')]
 ctx=dict(ROOT=ROOT,args=SimpleNamespace(kernel=ROOT/'kernel',uzenet_firmware=ROOT/'firmware-client'))
 exec(textwrap.dedent(block),ctx)
 h=hashlib.sha256(b'Joust v1 development source provenance\0')
 if baseline:ctx['inputs']=[path for path in ctx['inputs'] if (base/'source'/path.relative_to(ROOT)).exists()]
 for path in ctx['inputs']:h.update(overrides.get(path,path.read_bytes()).replace(b'\r\n',b'\n'))
 h.update((ROOT/'default/audio-complete/JOUST.SFX').read_bytes());h.update(str((184,38)).encode())
 return h.hexdigest(),ctx['inputs']
old_build=(base/'source/tools/build_native.py').read_bytes()
old_inputs={ROOT/path.relative_to(base/'source'):path.read_bytes() for path in (base/'source').rglob('*') if path.is_file()}
old_digest,_=provenance(old_build.decode(),old_inputs,True)
assert old_digest==(base/'network-source-sha256.txt').read_text().strip()
current_digest,provenance_inputs=provenance((ROOT/'tools/build_native.py').read_text(),{})
assert current_digest==(n/'network-source-sha256.txt').read_text().strip()
rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();digest=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:]
program=0;offset=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);size=r[0];addr=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:
  assert image[512+offset+addr:512+offset+addr+size]==r[4:4+size];program+=size
assert program==60762
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1968','RAM tiles: 61','Stack space: 176','Required stack reserve: 176'))
assert '143' in (n/'kernel/joust_network_compat.h').read_text()
compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0];assert '7.3.0' in compiler
def nm(path,sizes=False):
 return {v[-1]:int(v[1 if sizes else 0],16) for l in subprocess.check_output(['avr-nm',*(['-S'] if sizes else ['-n']),str(path)],text=True).splitlines() if len(v:=l.split())==(4 if sizes else 3)}
elf=n/'JOUST78.elf';sym=nm(elf);sizes=nm(elf,True);bs=nm(base/'JOUST78.elf',True)
assert sizes['ram']==1005 and sizes['UpdateDLWithBackgroundSprites']==76
changes={'ram':(1037,1005),'UpdateDLWithBackgroundSprites':(82,76),'MuteAudio':(58,54),'SilenceSFXIfPlaying':(92,84),'JoustServiceSFXVoice':(138,128),'InitializeWave':(164,148)}
assert {k:(bs[k],sizes[k]) for k in sizes.keys()&bs.keys() if bs[k]!=sizes[k]}==changes
assert sizes['WaitVsync']==30 and sizes['UartReadChar']==38
assert not any(k.startswith(('Ref','map_result','map_cases')) for k in sym)
assert sym['sprites']==sym['ram_tiles']+61*32-152
def disasm(path,at,size):return subprocess.check_output(['avr-objdump','-d',f'--start-address={at}',f'--stop-address={at+size}',str(path)],text=True)
for name in ('JoustNet_Pump','JoustNet_Stop'):assert re.search(r'rcall.*<UartReadChar>',disasm(elf,sym[name],sizes[name]))
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('remote','get-url','origin')=='https://github.com/weber21w/cuzebox-ex.git'
head=git('ls-remote','origin','HEAD').split()[0]
assert git('rev-parse','HEAD')==head==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
assert all(s in (base/'cuex-build.log').read_text() for s in ('-DENABLE_OPENSSL=1','-DFLAG_AVR_TIMER1_CLOCK=1','-DFLAG_AVR_GPIO=1'))
unit_dir=n/'ram143-map-unit';unit=read(unit_dir/'result.json')
assert unit['live_addresses']==1005 and unit['removed_addresses']==32 and unit['full_ram_canary']
audit=[];fixtures=sorted(unit_dir.glob('*.elf'));assert len(fixtures)==33
for fixture in fixtures:
 us=nm(fixture);uz=nm(fixture,True);data=fixture.with_suffix('.sram').read_bytes();assert len(data)==4096
 at=lambda name:us[name]&4095
 assert uz['storage']==1007 and data[at('storage'):at('storage')+1007]==bytes([105])*1007
 assert data[at('map_result')]==165 and data[at('map_error')]==0
 count=int.from_bytes(data[at('map_cases'):at('map_cases')+2],'little')
 assert count==(1005 if fixture.stem=='live' else 0)
 audit.append(dict(fixture=fixture.stem,cases=count,result=165))
paired=read(n/'room143-final/result.json');attract=read(n/'attract143-final/result.json');audio=read(n/'audio143-final/result.json');no_spi=read(n/'audio143-final-no-spi/result.json');parity=read(n/'ram143-final-parity/result.json')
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
assert parity['canonical_bytes']==1146 and parity['current_ram_bytes']==1005 and parity['baseline_ram_bytes']==1037
probes=[attract,*paired['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False'],*parity['stack_probes']]
for q in probes:assert q['stack_guard']==16 and q['stack_available']==176 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==176
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'spi',cases),(Path('/tmp/joust143-final-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust143-'+('video' if backend=='spi' else 'synth')+'-final.log').read_text()
 for name in names:
  s=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in s and 'pace_misses=0' in s and 'logic-field image-hold failures=0' in s
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',s)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',s)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',s)[1]),stack=int(re.search(r'stack high-water=(\d+)',s)[1]),guard=int(re.search(r'untouched_guard=(\d+)',s)[1])))
 assert '61 additional sprite cells; all slots 0..60 referenced' in log
assert sum(m['fields'] for m in metrics)==9220 and min(m['guard'] for m in metrics)>=16
assert Path('/tmp/joust143-final-offline/JOUST78.elf').exists()
assert 'Native build: /tmp/joust143-final-offline/JOUST78.hex' in Path('/tmp/joust143-offline-final.log').read_text()
assert not dest.exists(),dest
dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,elf,n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):copy(path,path.name)
for name in ('build','video','attract','room','synth','audio','unit','parity','no-spi','offline'):copy(Path('/tmp/joust143-'+name+'-final.log'),name+'.log')
copy(base/'cuex-build.log','cuex-build.log');copy(n/'iteration272-verification.json','baseline142-verification.json')
for folder in ('room143-final','attract143-final','audio143-final','audio143-final-no-spi','ram143-final-parity'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):
  assert len(read(scopes))==19;copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'ram143-final-parity/states.bin','parity-input-states.bin')
for path in sorted(unit_dir.iterdir()):
 if path.suffix in ('.elf','.hex','.sram','.c','.json','.inc','.o'):copy(path,Path('unit')/path.name)
(dest/'native-machine-result-audit.json').write_text(json.dumps(audit,indent=2)+'\n')
for name in changes:
 if name!='ram':(dest/(name+'-disassembly.txt')).write_text(disasm(elf,sym[name],sizes[name]))
copy(n/'kernel/joust_ram_translate.S','active-ram-translator.S')
copy(n/'kernel/joust_asm_offsets.h','active-asm-offsets.h')
sources=[str(path.relative_to(base/'source')) for path in (base/'source').rglob('*') if path.is_file()]
sources+='src/ram.c tools/native_packed_ram_writer_avr.S tests/native_packed_ram_writer_avr.c tools/check_packed_ram_writer_assembly.py tools/check_packed_writer_rom_parity.py tools/finalize_packed_writer141.py docs/reference/packed_ram_writer.c.txt docs/reference/packed_ram_build140.c.txt docs/iteration_271_packed_ram_writer_assembly.md include/joust7800_packed_flags.h'.split()
sources += 'src/render.c tools/native_background_init_avr.S tools/native_background_init_codegen.py tests/native_background_init_avr.c tools/check_background_init_assembly.py tools/check_background_init_rom_parity.py tools/finalize_background_init142.py docs/reference/native_background_init.c.txt docs/iteration_272_background_init_assembly.md'.split()
sources += 'include/joust7800_native142_ram_layout.h docs/reference/native143_removed_ram.json docs/reference/platform_stub_build142.c.txt tools/check_ram143_rom_parity.py tools/check_ram143_map.py tests/native_ram143_map_avr.c tools/finalize_ram143.py docs/iteration_273_61_ram_tiles.md tools/joust_ram_layout.py tools/native_nmi_sfx_avr.S tools/native_wave_transition_avr.S'.split()
sources += [str(path.relative_to(ROOT)) for path in provenance_inputs]
for rel in sorted(set(sources)):copy(ROOT/rel,Path('source')/rel)
copy(ROOT/'default/audio-complete/JOUST.SFX','JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');assert not limit['authenticated_scores_verified'] and limit['weak_hook_returns_zero'] and limit['adapter_has_no_score_override']
assert sha(emulator/'third_party/uzenet/src/un_endpoint.c')==limit['endpoint_sha256']
copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=143,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,flash_saved_this_build=old['program_bytes']-program,compiler=compiler,ram_tiles=61,fixed_sram=1968,stack_available=176,required_stack_reserve=176,required_test_guard=16,game_state_bytes=1005,room_payload_bytes=1008,room_chunks=63,ram_saved_this_build=32,tiles_added_this_build=1,removed_ram_ranges=metadata["ranges"],enemy_spawn_input_aliases_preserved=True,all_live_timer_widths_unchanged=True,emulator=old['emulator'],baseline142_archive_verified=True,baseline142_sha256=old['rom_sha256'],baseline142_manifest_sha256=sha(n/'iteration272-verification.json'),ram_map_unit=unit,native_unit_layouts_verified=33,native_unit_machine_results_verified=33,packed_writer_asm_bytes=86,packed_reader_c_bytes_remaining=32,private_kernel_unchanged=True,private_kernel_uart_source_sha256=sha(ROOT/'kernel/uzeboxCore.c'),private_kernel_engine_source_sha256=sha(ROOT/'kernel/uzeboxVideoEngine.c'),private_kernel_mode_source_sha256=sha(ROOT/'kernel/videoMode13/videoMode13.c'),shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,paired=paired,attract=attract,audio=audio,no_spi_audio=no_spi,native_parity=parity,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,offline_build_passed=True,score_service_limitation=limit,live_tls_current_build_not_retested=True,online_leaderboard_ui_enabled=False,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration273-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
