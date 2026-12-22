"""Audit and archive local build 132 after its Linux/CUEX verification runs."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--emulator', type=Path, required=True)
p.add_argument('--shared-kernel', type=Path, required=True)
p.add_argument('--logs', type=Path, default=Path('/tmp'))
p.add_argument('--synth-build-dir', type=Path, default=Path('/tmp/joust132-synth'))
p.add_argument('--offline-build-dir', type=Path, default=Path('/tmp/joust132-offline'))
p.add_argument('--baseline-rom', type=Path, default=ROOT/'default/native/iteration261-build131/JOUST78.UZE')
a = p.parse_args()
n = ROOT/'default/native'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
read = lambda path: json.loads(path.read_text())
rom = ROOT/'default/JOUST78.UZE'
digest = sha(rom)
paired = read(n/'room132/result.json')
score_limit = read(n/'score_value123-service-limitation.json')
assert not score_limit['authenticated_scores_verified'] and score_limit['weak_hook_returns_zero'] and score_limit['adapter_has_no_score_override']
attract = read(n/'attract132/result.json')
audio = read(n/'audio132/result.json')
unit = read(a.baseline_rom.parent/'score-requests131-assembly.json')
flags=read(n/'packed-flags132-assembly.json')
code_test=read(n/'packed-code132-assembly.json')
parity=read(n/'trim132-parity/result.json')
no_spi=read(n/'audio132-no-spi/result.json')
control = read(a.baseline_rom.parent/'object-control82-assembly.json')
live = read(a.baseline_rom.parent/'auto-tls128.json')
old_live_digest=read(n/'iteration258-verification.json')['rom_sha256']
converter = read(n/'iteration261-build131/score_value123-assembly.json')
assert unit['cases']==466944 and all(v for k,v in unit.items() if k not in ('cases','timing'))
assert all(t['asm_max']<=t['c_max'] for t in unit['batches'])
assert control['total_cases']==290816 and control['workspace_alias_addresses_equal'] and control['workspace_alias_calls']
assert live['rom_sha256']==old_live_digest and live['authorized_link_pong'] and live['server_and_hostname_verified']
assert live['client_key_matches'] and live['credentials_outside_repository']
assert not live['rooms_created'] and not live['scores_submitted']
assert len(live['saved_ssl_boots'])==2
for boot in live['saved_ssl_boots']:
    assert boot['ssl_link']['host']=='uzenet.us' and boot['ssl_link']['port']==34567 and boot['ssl_link']['type']&256
    assert boot['ssl_link']['open'] and boot['ssl_link']['state']==5 and boot['ssl_link']['error']==0
    assert boot['transparent_mode'] and boot['uart_errors']==0 and boot['network_phase']==0
assert converter['cases']==2401408 and converter['both_seats_exhaustive']
assert (a.offline_build_dir/'JOUST78.elf').exists()
assert paired['rom_sha256']==attract['rom_sha256']==digest
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged']
assert paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(all(row) for row in paired['both_seat_reentry'])
assert all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps'])
assert paired['uart_errors']==0 and paired['stack_guard']==16
assert attract['two_ai_players'] and attract['wave']==20 and attract['peak_birds']>=8
assert all(attract[k] for k in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
probes = [no_spi['True'],no_spi['False'],attract, *paired['stack_probes'], audio['True'], audio['False']]
for probe in probes:
    assert probe['stack_measured_from_main'] and probe['stack_guard']==16 and probe['stack_available']==192
    assert probe['untouched_stack']>=16 and probe['peak_stack']+probe['untouched_stack']==192
old = read(n/'iteration261-verification.json')
assert sha(a.baseline_rom)==old['rom_sha256']
for rel,expected in old['evidence_sha256'].items():
    assert sha(a.baseline_rom.parent/rel)==expected,rel
for name, want in old['shared_kernel_hashes_unchanged'].items():
    assert sha(a.shared_kernel/name)==want
image = rom.read_bytes()
assert image[61952:]==(n/'iteration261-build131/JOUST78.UZE').read_bytes()[61952:]
program = 0
base = 0
for line in (n/'JOUST78.hex').read_text().splitlines():
    record = bytes.fromhex(line[1:])
    count = record[0]
    address = int.from_bytes(record[1:3], 'big')
    if record[3]==4:
        base = int.from_bytes(record[4:6], 'big')<<16
    if record[3]==0:
        assert image[512+base+address:512+base+address+count]==record[4:4+count]
        program += count
assert program==61246 and len(image)==187904
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 2112','RAM tiles: 56','Stack space: 192'))
assert '132' in (n/'kernel/joust_network_compat.h').read_text()
cases = 'chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split()
metrics = []
for folder, backend, names in ((n,'spi',cases),(a.synth_build_dir,'synth',['maxpool'])):
    log = (a.logs/('joust132-'+('video' if backend=='spi' else 'synth')+'.log')).read_text()
    for name in names:
        text = (folder/(name+'_video_check.txt')).read_text()
        assert 'bad_sync_frames=0 compositor_overruns=0' in text
        assert 'pace_misses=0' in text and 'logic-field image-hold failures=0' in text
        assert name+' source-sprite reference: 0 mismatches' in log
        metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',text)[1]),
                            prepare=int(re.search(r'prepare cycles max=(\d+)',text)[1]),
                            compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',text)[1]),
                            stack=int(re.search(r'stack high-water=(\d+)',text)[1]),
                            guard=int(re.search(r'untouched_guard=(\d+)',text)[1])))
    assert '56 additional sprite cells; all slots 0..55 referenced' in log
assert min(m['guard'] for m in metrics)>=16
emulator = a.emulator.resolve()
git = lambda *args: subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('remote','get-url','origin')=='https://github.com/weber21w/cuzebox-ex.git'
remote_head = git('ls-remote','origin','HEAD').split()[0]
assert git('rev-parse','HEAD')==remote_head==old['emulator']['commit']
cuex_build_log = n/'iteration261-build131/cuex-build.log'
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']==live['emulator_sha256']
assert sha(emulator/'third_party/uzenet/src/un_endpoint.c')==score_limit['endpoint_sha256']
cuex_log = cuex_build_log.read_text()
assert all(flag in cuex_log for flag in ('-DENABLE_OPENSSL=1','-DFLAG_AVR_TIMER1_CLOCK=1','-DFLAG_AVR_GPIO=1'))
symbols = {v[3]:int(v[1],16) for line in subprocess.check_output(['avr-nm','-S',str(n/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==4}
assert symbols['JoustNet_ScoreFetchReply']==154 and symbols['JoustNet_ScoreOpen']==46 and symbols['JoustNet_ScoreReplyHead']==128 and symbols['JoustScores_Observe']==186 and symbols['JoustNet_ScoreValue']==88 and symbols['JoustNet_EarlyReply']==90 and symbols['JoustNet_RoomReply']==184 and symbols['JoustNet_JoinEntry']==70 and symbols['JoustNet_Complete']==250 and symbols['JoustNet_Pump']==970 and symbols['JoustNet_ScoreRequests']==354
addresses = {v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(n/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
converter_at=addresses['JoustNet_ScoreValue']
baseline_symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(a.baseline_rom.parent/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
baseline_at=baseline_symbols['JoustNet_ScoreValue']
assert image[512+converter_at:512+converter_at+88]==a.baseline_rom.read_bytes()[512+baseline_at:512+baseline_at+88]
assert all(symbols[name]==size for name,size in dict(JoustNet_Status=8,JoustNet_Seat=8,JoustNet_Reason=6,JoustNet_Seed=10,JoustNet_Players=8,JoustNet_Name=26,JoustNet_Stalled=56).items())
assert addresses['JoustNet_Workspace']==addresses['JoustScores_Data']==addresses['JoustBorrowWorkspace']
assert symbols['JoustNet_Begin']==34 and symbols['JoustNet_End']==28
assert symbols['JoustScores_LocalBegin']==42 and symbols['um_write']==40
assert symbols['uart_tx_buf']==4 and symbols['uart_tx_head']==symbols['uart_tx_tail']==1
assert not any(name.startswith('UartSendChar') for name in addresses)
old_source=(a.baseline_rom.parent/'source/joust_net.c').read_text()
adapter='u8 um_write(u8 byte){return UartSendChar(byte)==0;}'
assert 'JoustNet_ScoreRequests(time);' in old_source
ref=(ROOT/'docs/reference/network_score_requests.c.txt').read_text().split('void JoustNet_ScoreRequests(u16 time){\n',1)[1].rsplit('\n}',1)[0]
assert ref in (n/'iteration260-build130/source/joust_net.c').read_text()
assert sha(ROOT/'kernel/uzeboxCore.c')==sha(a.baseline_rom.parent/'source/kernel/uzeboxCore.c')
assert 'RefScoreRequests' not in addresses
assert 'JoustNet_ScoreRequests(time);' in (ROOT/'joust_net.c').read_text()
kernel=(ROOT/'kernel/uzeboxCore.c').read_text()
start=kernel.index('\ts8 UartSendChar(u8 data){');stop=kernel.index('\n\tvoid InitUartTxBuffer()',start)
assert (ROOT/'docs/reference/uart_tx_adapter.c.txt').read_text().split('*/\n',1)[1]==adapter+'\n'+kernel[start:stop].strip()+'\n'
at=addresses['um_write'];code=image[512+at:512+at+40]
head=addresses['uart_tx_head']&65535;tail=addresses['uart_tx_tail']&65535
assert code[:4]==bytes((0x90,0x91,head&255,head>>8))
assert code[8:12]==bytes((0x20,0x91,tail&255,tail>>8))
assert code[16:20]==bytes((0xe0,0x91,head&255,head>>8))
assert code[26:28]==bytes.fromhex('8083')
assert code[28:32]==bytes((0x90,0x93,head&255,head>>8))
assert code[32:]==bytes.fromhex('81e0089588270895')
uart_disasm=subprocess.check_output(['avr-objdump','-d',f'--start-address={at}',f'--stop-address={at+40}',str(n/'JOUST78.elf')],text=True)
mnemonics=re.findall(r'^\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+([a-z]+)',uart_disasm,re.M)
assert mnemonics=='lds inc andi lds cp breq lds ldi subi sbci st sts ldi ret eor ret'.split(),mnemonics
assert 'JoustScores_Close' not in addresses and 'JoustScores_Board' not in addresses
assert '#define JOUST_ONLINE_LEADERBOARD_UI 0' in (ROOT/'joust_frontend.h').read_text()
borrow_at=addresses['JoustBorrowWorkspace'];old_borrow=baseline_symbols['JoustBorrowWorkspace']
assert symbols['JoustBorrowWorkspace']==46
assert image[512+borrow_at:512+borrow_at+46]==a.baseline_rom.read_bytes()[512+old_borrow:512+old_borrow+46]
marker = addresses['joust_network_step_done']
assert addresses['JoustNet_Complete']<=marker<addresses['JoustNet_Complete']+250
assert image[512+marker:514+marker]==bytes(2)
dest = n/'iteration262-build132'
dest.mkdir(exist_ok=True)
for path in (rom,n/'JOUST78.elf',n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png'):
    shutil.copy2(path,dest/path.name)
for folder, label in (('room132','room132'),('attract132','attract132'),('audio132','audio132')):
    shutil.copy2(n/folder/'result.json',dest/(label+'-result.json'))
for name in ('build','video','attract','room','synth','audio','flags','code','parity','no-spi','offline'):
    shutil.copy2(a.logs/('joust132-'+name+'.log'),dest/(name+'.log'))
shutil.copy2(cuex_build_log,dest/'cuex-build.log')
shutil.copy2(n/'iteration261-build131/baseline123-scores-attempt.log',dest/'baseline123-scores-attempt.log')
for rel in ('third_party/uzenet/src/un_endpoint.c','cu_esp_uzenet.c','cu_esp_uzenet_net.inc'):
    target=dest/'cuex-source'/rel
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(emulator/rel,target)
shutil.copy2(n/'score_value123-service-limitation.json',dest/'score-service-limitation.json')
shutil.copy2(a.baseline_rom.parent/'uart-tx130-assembly.json',dest/'uart-tx130-assembly.json')
shutil.copy2(a.baseline_rom.parent/'score-requests131-assembly.json',dest/'score-requests131-assembly.json')
for name in ('packed-flags132-assembly.json','packed-code132-assembly.json'):
    shutil.copy2(n/name,dest/name)
shutil.copy2(n/'trim132-parity/result.json',dest/'trim132-parity.json')
shutil.copy2(n/'audio132-no-spi/result.json',dest/'audio132-no-spi-result.json')
shutil.copy2(n/'trim132-parity/states.bin',dest/'parity-input-states.bin')
for folder in ('audio132','audio132-no-spi'):
    for boot in ('with-bl5','without-bl5'):
        scopes=n/folder/boot/'synth-scopes.json'
        if scopes.exists():
            assert len(read(scopes))==19
            shutil.copy2(scopes,dest/(folder+'-'+boot+'-synth-scopes.json'))
shutil.copy2(a.baseline_rom.parent/'score-lifecycle129-assembly.json',dest/'score-lifecycle129-assembly.json')
shutil.copy2(a.baseline_rom.parent/'barrier128-assembly.json',dest/'barrier128-assembly.json')
shutil.copy2(a.baseline_rom.parent/'object-control82-assembly.json',dest/'object-control82-assembly.json')
shutil.copy2(a.baseline_rom.parent/'auto-tls128.json',dest/'auto-tls128.json')
shutil.copy2(a.baseline_rom.parent/'cuex4-development-identity.png',dest/'cuex4-development-identity.png')
shutil.copy2(a.baseline_rom.parent/'accessors127-assembly.json',dest/'accessors127-assembly.json')
shutil.copy2(a.baseline_rom.parent/'score_fetch126-assembly.json',dest/'score_fetch126-assembly.json')
(dest/'uart-tx-disassembly.txt').write_text(uart_disasm)
for name,length,prefix,elf,table in [('JoustNet_ScoreRequests',354,'score-requests',n/'JOUST78.elf',addresses),('JoustNet_Pump',970,'pump',n/'JOUST78.elf',addresses),('JoustNet_Pump',970,'baseline131-pump',a.baseline_rom.parent/'JOUST78.elf',baseline_symbols)]:
    loc=table[name]
    (dest/(prefix+'-disassembly.txt')).write_text(subprocess.check_output(['avr-objdump','-d',f'--start-address={loc}',f'--stop-address={loc+length}',str(elf)],text=True))
old_at=baseline_symbols['um_write']
(dest/'baseline131-uart-tx.txt').write_text(subprocess.check_output(['avr-objdump','-d',f'--start-address={old_at}',f'--stop-address={old_at+40}',str(a.baseline_rom.parent/'JOUST78.elf')],text=True))
shutil.copy2(a.baseline_rom.parent/'score_value123-assembly.json',dest/'score_value123-assembly.json')
for name in cases:
    shutil.copy2(n/(name+'_video_check.txt'),dest/(name+'_video_check.txt'))
shutil.copy2(a.synth_build_dir/'maxpool_video_check.txt',dest/'synth_maxpool_video_check.txt')
sources = ('tools/finalize_ram132.py tools/check_trimmed_rom_parity.py tools/check_packed_rom_parity.py tools/check_packed_state_parity.py tools/joust_ram_layout.py tools/check_packed_flags_assembly.py tools/check_packed_code_assembly.py tests/native_packed_flags_avr.c tests/native_packed_code_avr.c include/joust7800_config.h include/joust7800_ram_layout.h include/joust7800_packed_ram_layout.h include/joust7800_native_ram_layout.h include/joust7800_packed_flags.h include/joust7800_ram.h docs/reference/native_title_ram_layout.h.txt docs/iteration_262_native_ram_savings.md default/native/kernel/joust_asm_offsets.h default/native/kernel/joust_network_compat.h tools/native_net_score_requests_avr.S docs/reference/network_score_requests.c.txt tests/native_net_score_requests_avr.c tools/check_net_score_requests_assembly.py docs/iteration_261_network_score_requests_assembly.md tools/finalize_score_requests131.py AGENTS.md HANDOFF.md README.md kernel/uzeboxCore.c tools/native_uart_tx_avr.S docs/reference/uart_tx_adapter.c.txt tests/native_uart_tx_avr.c tools/check_uart_tx_assembly.py joust_frontend.h tools/native_score_lifecycle_avr.S docs/reference/network_score_lifecycle.c.txt tests/native_score_lifecycle_avr.c tools/check_score_lifecycle_assembly.py joust_native.c tools/native_object_control_avr.S tests/native_object_control_avr.c tools/check_object_control_assembly.py tools/native_net_barrier_avr.S docs/reference/network_barrier_gates.c.txt docs/reference/network_workspace.c.txt tests/native_net_barrier_avr.c tools/check_net_barrier_assembly.py tools/check_uzenet_autotls.py docs/iteration_260_uart_tx_assembly.md joust_net.c joust_prediction.h '
           'docs/reference/network_accessors.c.txt tools/native_net_accessors_avr.S tests/native_net_accessors_avr.c tools/check_net_accessors_assembly.py tests/native_net_queries_avr.c tools/check_net_queries_assembly.py joust_net.h docs/reference/network_score_fetch.c.txt docs/reference/network_score_head.c.txt tools/native_net_queries_avr.h tools/native_net_score_fetch_avr.S tools/native_net_score_head_avr.S tools/native_net_score_observe_avr.S tools/native_net_score_value_avr.S '
           'tests/native_net_score_fetch_avr.c tools/check_net_score_fetch_assembly.py tests/native_net_score_head_avr.c tools/check_net_score_head_assembly.py tools/build_native.py '
           'default/Makefile gameinfo.properties tools/stack_probe.py tools/check_native_video.py tests/native_video_headless.c '
           'tools/check_joust_attract.py tools/check_joust_room.py tools/check_audio_runtime.py tools/check_joust_end_reply.py tools/finalize_uart_tx130.py').split()
for rel in sources:
    target = dest/'source'/rel
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(ROOT/rel,target)
compiler = subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0]
assert '7.3.0' in compiler
assert not any(name.startswith(('RefWrite','RefSend','RefLocalBegin','RefClose','RefBoard','RefBegin','RefEnd','RefStatus','RefSeat','RefReason','RefPlayers','RefSeed','RefStalled','RefName')) for name in addresses)
assert 'RefFetch' not in addresses and 'RefHead' not in addresses and 'RefOpen' not in addresses and 'score_open' not in addresses
assert 'memcpy_P' not in addresses
assert 'score_value' not in addresses and '__muluhisi3' not in addresses and '__umulhisi3' not in addresses
assert old['emulator']['commit']==remote_head

assert flags['cases']==49920 and flags['c_and_assembly_match'] and flags['whole_ram_unchanged_outside_flags']
assert code_test['cases']==503552 and code_test['all_25_slots'] and code_test['ram_canaries'] and code_test['zero_register']
assert parity['rom_sha256']==digest
assert parity['updates']==384 and parity['fixtures']==96 and parity['mismatches']==0
assert parity['canonical_bytes']==1199 and parity['current_ram_bytes']==1149 and parity['baseline_ram_bytes']==1165
assert all(q['stack_guard']==16 and q['untouched_stack']>=16 for q in parity['stack_probes'])
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert no_spi['True']['status']==3 and no_spi['False']['status']==1
for q in (no_spi['True'],no_spi['False']):assert q['audio_enabled'] and q['fallback_game_started']
from joust_ram_layout import RamLayout
legacy=RamLayout(True,trimmed=False);trimmed=RamLayout(True,trimmed=True)
assert legacy.size==1165 and trimmed.size==1149 and trimmed.flags_offset==1119
legacy_live={b+k:o+k for b,n,o in legacy.regions[:-1] for k in range(n)}
current_live={b+k:o+k for b,n,o in trimmed.regions[:-1] for k in range(n)}
assert set(legacy_live)-set(current_live)==set(range(0x2200,0x220e))
assert not set(current_live)-set(legacy_live)
for addr,off in current_live.items():
    assert off==legacy_live[addr]-(14 if legacy_live[addr]>=514 else 0)
assert trimmed.regions[-1]==(0x27d0,30,1119) and (trimmed.size+3)%16==0
assert symbols['ram']==1149
assert not any(name in addresses for name in ('SetupTitleDisplayList','AnimateTitleScreenFrame'))
assert (ROOT/'docs/reference/native_title_ram_layout.h.txt').read_text().split('*/\n',1)[1]==(ROOT/'include/joust7800_packed_ram_layout.h').read_text()


report = dict(build=132,published=False,rom_sha256=digest,program_bytes=program,flash_free=61440-program,compiler=compiler,
              ram_tiles=56,fixed_sram=2112,stack_available=192,required_stack_reserve=176,extra_stack_headroom=16,game_state_bytes=1149,ram_saved=16,required_test_guard=16,
              emulator=dict(repository=git('remote','get-url','origin'),commit=git('rev-parse','HEAD'),
                            source=str(emulator),remote_head_checked=remote_head,isolated_test_build=True,binary_sha256=sha(emulator/'cuzebox'),openssl=True,timer1_clock=True,gpio=True),
              baseline131_archive_verified=True,baseline131_sha256=sha(a.baseline_rom),
              attract=attract,paired=paired,audio=audio,no_spi_audio=no_spi,packed_flags=flags,packed_code=code_test,native_parity=parity,score_requests_baseline_build131=unit,score_requests_current_build_not_retested=True,score_service_limitation=score_limit,object_control_baseline_build128=control,live_tls_baseline_build128=live,live_tls_current_build_not_retested=True,converter_baseline=converter,converter_bytes_unchanged=True,
              score_fetch_asm_bytes=154,score_head_asm_bytes=128,native_title_bytes_removed=14,room_padding_bytes_removed=2,room_payload_bytes=1152,live_ram_offsets_verified=True,uart_tx_c_adapter_removed=True,uart_tx_asm_bytes=40,uart_tx_two_volatile_head_reads=True,uart_tx_data_stored_before_head=True,uart_tx_no_interrupt_masking_or_local_stack=True,private_kernel_uart_source_sha256=sha(ROOT/'kernel/uzeboxCore.c'),online_leaderboard_ui_enabled=False,borrower_bytes_unchanged=True,accessor_symbols={name:symbols[name] for name in ('JoustNet_Status','JoustNet_Seat','JoustNet_Reason','JoustNet_Seed','JoustNet_Players','JoustNet_Name','JoustNet_Stalled')},pump_c_bytes=970,score_requests_asm_bytes=354,score_requests_sequential_gates=True,offline_build_passed=True,
              video_fields=sum(m['fields'] for m in metrics),metrics=metrics,
              worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),
              peak_stack=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]),
              minimum_untouched_stack=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]),
              shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,
              appended_audio_and_scores_unchanged=True,full_pool_source_pixel_verified=True,hardware_tested=False)
assert not any(path.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for path in dest.rglob('*') if path.is_file())
report['evidence_sha256'] = {str(path.relative_to(dest)):sha(path) for path in sorted(dest.rglob('*')) if path.is_file()}
(n/'iteration262-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
